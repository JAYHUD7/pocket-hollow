#define _GNU_SOURCE
#ifdef __ANDROID__
#include <dlfcn.h>
#include <unistd.h>
#include <malloc.h>
#include <sched.h>
#include <sys/resource.h>
#include <android/log.h>
#else
#include <stdio.h>
#include <stdint.h>
#define ANDROID_LOG_INFO 0
#define ANDROID_LOG_ERROR 1
#define __android_log_print(prio, tag, ...) (fprintf(stderr, __VA_ARGS__), fputc('\n', stderr), fflush(stderr))
#endif
#include "fh_jni_shim.h"
#include <SDL3/SDL_main.h>
#include <aurora/aurora.h>
#include <aurora/dvd.h>
#include <aurora/event.h>
#include <aurora/main.h>
#include <dolphin/dvd.h>
#include <dolphin/gx/GXAurora.h>
#include <dolphin/vi.h>
#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_video.h>

#include "foxhollow_config.h"
#include "foxhollow_crash.h"
#include "foxhollow_mods.h"
#include "foxhollow_splash.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// ADPF: report the real CPU work time of every frame so Android can lower clocks when frames
// finish early (the old code sent one fake "16.5 of 16.7 ms" report, which kept clocks high).
// Called from aurora's end_frame on the game thread; the session is created on first call so it
// is bound to that thread.
typedef int (*FhFnReportWork)(void*, int64_t);
static void* sFhAdpfSess;
static FhFnReportWork sFhAdpfReport;
static int sFhAdpfTried;
#ifdef __ANDROID__
void aurora_fh_set_frame_limit(int limit, long long periodNs);
static int (*sFhAdpfSetTarget)(void*, int64_t);
#endif
// Heat guard (launcher / in-game toggle, off by default): when Android reports the phone is near its
// thermal limit, step the render scale down 0.5 at a time (never below 1.0x) so the GPU cools and 60 fps
// holds; step back up toward the chosen scale once it has stayed cool for a minute. Uses the NDK thermal
// API (Android 11+, looked up at runtime); does nothing on phones without it.
typedef void* (*FhFnThermAcquire)(void);
typedef float (*FhFnThermHeadroom)(void*, int);
typedef int (*FhFnThermStatus)(void*);
static int sFhHgApiTried, sFhHgFrames, sFhHgHot, sFhHgCool, sFhScaleInit;
static float sFhHgUser, sFhHgCur;
static void* sFhHgMgr;
static FhFnThermHeadroom sFhHgHeadroom;
static FhFnThermStatus sFhHgStatus;
static int sFhHgEnabled = -1;      // -1 = not read yet (FOXHOLLOW_HEAT_GUARD); written by the in-game menu
static int sFhPendingFps;          // >0 = new frame rate chosen in the in-game menu
static long long sFhPendingPeriodNs;
static int sFhPendingScaleX100;   // >0 = new render scale chosen in the in-game menu

void aurora_fh_set_fsr(int on);
void aurora_fh_set_aniso(int level);

// In-game settings bridge (FoxhollowActivity). These only store values; the game thread applies them.
JNIEXPORT void JNICALL Java_dev_foxhollow_android_FoxhollowActivity_nativeSetRenderScale(JNIEnv* e, jclass c, jfloat scale) {
  (void)e; (void)c;
  if (scale >= 0.5f && scale <= 8.0f) __atomic_store_n(&sFhPendingScaleX100, (int)(scale * 100.0f + 0.5f), __ATOMIC_RELEASE);
}
// 60 / 90 / 120. periodNs = the screen's exact period when it runs at that rate (119.88 Hz and the like), else 0.
JNIEXPORT void JNICALL Java_dev_foxhollow_android_FoxhollowActivity_nativeSetFrameRate(JNIEnv* e, jclass c, jint fps, jlong periodNs) {
  (void)e; (void)c;
  if (fps < 60 || fps > 120) return;
  __atomic_store_n(&sFhPendingPeriodNs, (long long)periodNs, __ATOMIC_RELAXED);
  __atomic_store_n(&sFhPendingFps, (int)fps, __ATOMIC_RELEASE);
}
// AUDIO tab, all in percent.
JNIEXPORT void JNICALL Java_dev_foxhollow_android_FoxhollowActivity_nativeSetVolumes(JNIEnv* e, jclass c, jint master, jint music,
    jint voices, jint effects, jint world, jint player, jint tricky, jint enemy, jint menu) {
  (void)e; (void)c;
  const int sfx[FH_SFX_USER_COUNT] = {world, player, tricky, enemy, menu};
  fhAudioSetUserVolumes(master, music, voices, effects, sfx);
}
JNIEXPORT void JNICALL Java_dev_foxhollow_android_FoxhollowActivity_nativeSetHeatGuard(JNIEnv* e, jclass c, jint on) {
  (void)e; (void)c;
  __atomic_store_n(&sFhHgEnabled, on ? 1 : 0, __ATOMIC_RELEASE);
}
JNIEXPORT void JNICALL Java_dev_foxhollow_android_FoxhollowActivity_nativeSetUpscaler(JNIEnv* e, jclass c, jint on) {
  (void)e; (void)c;
  aurora_fh_set_fsr(on);
}
void aurora_fh_set_game_filter(int id);
void aurora_fh_set_filter_strength(int pct);
void aurora_fh_set_filter2(int id, int pct);
JNIEXPORT void JNICALL Java_dev_foxhollow_android_FoxhollowActivity_nativeSetFilter2(JNIEnv* e, jclass c, jint id, jint pct) {
  (void)e; (void)c;
  aurora_fh_set_filter2(id, pct);
}
JNIEXPORT void JNICALL Java_dev_foxhollow_android_FoxhollowActivity_nativeSetFilterStrength(JNIEnv* e, jclass c, jint pct) {
  (void)e; (void)c;
  aurora_fh_set_filter_strength(pct);
}
JNIEXPORT void JNICALL Java_dev_foxhollow_android_FoxhollowActivity_nativeSetScreenFilter(JNIEnv* e, jclass c, jint id) {
  (void)e; (void)c;
  aurora_fh_set_game_filter(id);
}
JNIEXPORT void JNICALL Java_dev_foxhollow_android_FoxhollowActivity_nativeSetAniso(JNIEnv* e, jclass c, jint level) {
  (void)e; (void)c;
  aurora_fh_set_aniso(level);
}

static int fhHeatGuardApi(void) {
#ifndef __ANDROID__
  return 0;
#else
  if (!sFhHgApiTried) {
    sFhHgApiTried = 1;
    void* lib = dlopen("libandroid.so", RTLD_NOW | RTLD_LOCAL);
    FhFnThermAcquire acquire = lib ? (FhFnThermAcquire)dlsym(lib, "AThermal_acquireManager") : NULL;
    sFhHgHeadroom = lib ? (FhFnThermHeadroom)dlsym(lib, "AThermal_getThermalHeadroom") : NULL;
    sFhHgStatus = lib ? (FhFnThermStatus)dlsym(lib, "AThermal_getCurrentThermalStatus") : NULL;
    sFhHgMgr = (acquire && (sFhHgHeadroom || sFhHgStatus)) ? acquire() : NULL;
    __android_log_print(ANDROID_LOG_INFO, "foxhollow", "heat guard: thermal API %s", sFhHgMgr ? "available" : "unavailable");
  }
  return sFhHgMgr != NULL;
#endif
}

static void fhApplyScale(float scale) {
  sFhHgCur = scale;
  sFhHgHot = sFhHgCool = 0;
  VISetFrameBufferScale(scale);
}

extern int setWidescreen(unsigned char v);
/* Quick save / load requested from the PDA menu; run on the game thread in fhHeatGuardFrame. */
extern int fhQuickSaveWrite(const char* path);
extern int fhQuickLoadRead(const char* path);
extern int fhQuickSaveCurrentSlot(void);
static volatile int sFhQsRequest;   /* 1 = save, 2 = load */
static volatile int sFhQsResult;    /* 0 pending/none, 1 ok, -1 not here, -2 error, -3 empty */
static void fhQuickSavePath(char* out, size_t n, int slot) {
  const char* u = fhConfigUserPath();
  snprintf(out, n, "%s/quicksave_slot%d.bin", u ? u : ".", slot + 1);
}
#ifndef __ANDROID__
#include <time.h>
#include <SDL3/SDL.h>
#include <sys/stat.h>
/* PC "last spot" save: userdata/resume_slotN.bin, refreshed every 10 s and when the game is closed, so a crash or a
 * closed window never costs more than a few seconds. The memory card is not touched. A spot left over from the last
 * session that is newer than the memory card is not overwritten until the player has loaded it or played on for two
 * minutes; it is then kept once more as resume_prev_slotN.bin. */
static int sFhResumeSlot = -1;
static int sFhResumeArmed;
static int sFhResumeOffer;
static Uint64 sFhResumeSince;
static void fhResumePath(char* out, size_t n, int slot, const char* kind) {
  const char* u = fhConfigUserPath();
  snprintf(out, n, "%s/resume_%sslot%d.bin", u ? u : ".", kind, slot + 1);
}
static long long fhFileTime(const char* path) {
  struct stat st;
  return stat(path, &st) == 0 ? (long long)st.st_mtime : 0;
}
static void fhResumeService(Uint64 now) {
  char path[1100], prev[1100];
  int slot = fhQuickSaveCurrentSlot();
  if (slot < 0 || slot > 2) return;
  fhResumePath(path, sizeof(path), slot, "");
  if (slot != sFhResumeSlot) {
    const char* u = fhConfigUserPath();
    long long left = fhFileTime(path);
    snprintf(prev, sizeof(prev), "%s/MemoryCardA.USA.raw", u ? u : ".");
    sFhResumeSlot = slot;
    sFhResumeSince = now;
    sFhResumeOffer = left != 0 && left > fhFileTime(prev) + 5;
    sFhResumeArmed = !sFhResumeOffer;
  }
  if (!sFhResumeArmed) {
    if (now - sFhResumeSince < 120000) return;
    fhResumePath(prev, sizeof(prev), slot, "prev_");
    remove(prev);
    rename(path, prev);
    sFhResumeArmed = 1;
  }
  fhQuickSaveWrite(path);
}
/* PC: every 10 s, where a quick save would work, write one to userdata/trail/<date>-<time>.bin (under 2 KB). They mark
 * where the player was at any moment, so a reported spot can be opened in a separate copy. Saves are not touched. */
static void fhTrailService(void) {
  static Uint64 next;
  static int madeDir;
  Uint64 now = SDL_GetTicks();
  if (now < next) return;
  next = now + 1000;
  const char* u = fhConfigUserPath();
  char path[1060], stamp[32];
  time_t t = time(NULL);
  struct tm* tm = localtime(&t);
  if (u == NULL || tm == NULL) return;
  if (!madeDir) {
    snprintf(path, sizeof(path), "%s/trail", u);
    SDL_CreateDirectory(path);
    madeDir = 1;
  }
  strftime(stamp, sizeof(stamp), "%m%d-%H%M%S", tm);
  snprintf(path, sizeof(path), "%s/trail/%s.bin", u, stamp);
  if (fhQuickSaveWrite(path) == 1) {
    next = now + 10000;
    fhResumeService(now);
  }
}
/* Called when the player closes the game: one last save of the spot (kept from up to 10 s ago if this is no place to save). */
void fhPcResumeOnClose(void) {
  char path[1100];
  if (!sFhResumeArmed || fhQuickSaveCurrentSlot() != sFhResumeSlot) return;
  fhResumePath(path, sizeof(path), sFhResumeSlot, "");
  fhQuickSaveWrite(path);
}
/* When the "last spot" save of the loaded file was written, 0 = none, -1 = no file loaded. */
long long fhPcResumeTime(void) {
  char path[1100];
  int slot = fhQuickSaveCurrentSlot();
  if (slot < 0 || slot > 2) return -1;
  fhResumePath(path, sizeof(path), slot, "");
  return fhFileTime(path);
}
int fhPcResumeOffered(void) { int r = sFhResumeOffer; sFhResumeOffer = 0; return r; }
#endif
static void fhQuickSaveService(void) {
  int req = sFhQsRequest;
#ifndef __ANDROID__
  if (req == 0) fhTrailService();
#endif
  if (req == 0) return;
  sFhQsRequest = 0;
  int slot = fhQuickSaveCurrentSlot();
  if (slot < 0 || slot > 2) { sFhQsResult = -1; return; }
  char path[1100];
  fhQuickSavePath(path, sizeof(path), slot);
#ifndef __ANDROID__
  if (req == 3) {
    fhResumePath(path, sizeof(path), slot, "");
    sFhQsResult = fhQuickLoadRead(path);
    if (sFhQsResult == 1) { sFhResumeSlot = slot; sFhResumeArmed = 1; }
    return;
  }
#endif
  sFhQsResult = req == 1 ? fhQuickSaveWrite(path) : fhQuickLoadRead(path);
}
extern void fhModsSetHdTextures(int on);
extern void fhModsSetCustomTextures(int on);
JNIEXPORT void JNICALL Java_dev_foxhollow_android_FoxhollowActivity_nativeSetCustomTextures(JNIEnv* e, jclass c, jint on) {
  (void)e; (void)c; fhModsSetCustomTextures(on);
}
JNIEXPORT void JNICALL Java_dev_foxhollow_android_FoxhollowActivity_nativeSetHdTextures(JNIEnv* e, jclass c, jint on) {
  (void)e; (void)c; fhModsSetHdTextures(on);
}
extern void aurora_fh_set_rumble(int pct);
JNIEXPORT void JNICALL Java_dev_foxhollow_android_FoxhollowActivity_nativeSetRumble(JNIEnv* e, jclass c, jint pct) {
  (void)e; (void)c; aurora_fh_set_rumble(pct);
}
JNIEXPORT void JNICALL Java_dev_foxhollow_android_FoxhollowActivity_nativeQuickRequest(JNIEnv* e, jclass c, jint what) {
  (void)e; (void)c; sFhQsResult = 0; sFhQsRequest = what;
}
JNIEXPORT jint JNICALL Java_dev_foxhollow_android_FoxhollowActivity_nativeQuickResult(JNIEnv* e, jclass c) {
  (void)e; (void)c; return sFhQsResult;
}
extern int fhUnlockAllSlotGet(int slot);
extern void fhUnlockAllSlotSet(int slot, int on);
/* Unlock All for the loaded save: -1 no save loaded, 0 not unlocked, 1 unlocked (tied to that slot). */
JNIEXPORT jint JNICALL Java_dev_foxhollow_android_FoxhollowActivity_nativeUnlockAllState(JNIEnv* e, jclass c) {
  (void)e; (void)c;
  int slot = fhQuickSaveCurrentSlot();
  if (slot < 0 || slot > 2) return -1;
  return fhUnlockAllSlotGet(slot);
}
JNIEXPORT jint JNICALL Java_dev_foxhollow_android_FoxhollowActivity_nativeUnlockAllMark(JNIEnv* e, jclass c) {
  (void)e; (void)c;
  int slot = fhQuickSaveCurrentSlot();
  if (slot < 0 || slot > 2) return 0;
  fhUnlockAllSlotSet(slot, 1);
  return 1;
}
/* Seconds since epoch of the current slot's quick save, 0 if none, -1 if no save file is loaded. */
JNIEXPORT jlong JNICALL Java_dev_foxhollow_android_FoxhollowActivity_nativeQuickSaveTime(JNIEnv* e, jclass c) {
  (void)e; (void)c;
  int slot = fhQuickSaveCurrentSlot();
  if (slot < 0 || slot > 2) return -1;
  char path[1100];
  fhQuickSavePath(path, sizeof(path), slot);
  FILE* f = fopen(path, "rb");
  if (!f) return 0;
  unsigned char h[12];
  size_t got = fread(h, 1, sizeof(h), f);
  fclose(f);
  if (got != sizeof(h) || memcmp(h, "FHQSAVE1", 8) != 0) return 0;
  unsigned int t;
  memcpy(&t, h + 8, 4);
  return (jlong)t;
}
extern int isWidescreen(void);
static void fhHeatGuardFrame(void) {
  fhQuickSaveService();
  if (fhConfigTakePendingScreenStyle()) {  /* aspect ratio changed in the in-game menu */
    AuroraSetDisplayAspect(fhConfigDisplayAspect());
    setWidescreen(isWidescreen() ? 1 : 0);
  }
  if (!sFhScaleInit) {
    sFhScaleInit = 1;
    sFhHgUser = sFhHgCur = fhConfigRenderScale();
  }
  // A scale picked in the in-game menu becomes the new target (and resets the guard).
  const int pending = __atomic_exchange_n(&sFhPendingScaleX100, 0, __ATOMIC_ACQ_REL);
  if (pending > 0) {
    sFhHgUser = pending / 100.0f;
    __android_log_print(ANDROID_LOG_INFO, "foxhollow", "settings: render scale %.2f", sFhHgUser);
    fhApplyScale(sFhHgUser);
  }
  int enabled = __atomic_load_n(&sFhHgEnabled, __ATOMIC_ACQUIRE);
  if (enabled < 0) {
    const char* v = getenv("FOXHOLLOW_HEAT_GUARD");
    enabled = (v != NULL && strcmp(v, "1") == 0) ? 1 : 0;
    __atomic_store_n(&sFhHgEnabled, enabled, __ATOMIC_RELEASE);
  }
  if (!enabled) {
    if (sFhHgCur != sFhHgUser) fhApplyScale(sFhHgUser);  // guard switched off while lowered: restore
    return;
  }
  if (++sFhHgFrames < 2 * (fhConfigFrameLimit() > 60 ? fhConfigFrameLimit() : 60) || !fhHeatGuardApi()) return;  // check about every 2 s
  sFhHgFrames = 0;
  if (sFhHgUser <= 1.0f) return;
  int hot, cool;
  const float h = sFhHgHeadroom ? sFhHgHeadroom(sFhHgMgr, 0) : -1.0f;
  if (h == h && h > 0.0f) {  // h == h: not NaN (NaN = asked too often or unsupported)
    hot = h >= 0.85f;
    cool = h <= 0.65f;
  } else if (sFhHgStatus) {
    const int st = sFhHgStatus(sFhHgMgr);
    hot = st >= 2;  // ATHERMAL_STATUS_MODERATE or worse
    cool = st == 0;
  } else {
    return;
  }
  sFhHgHot = hot ? sFhHgHot + 1 : 0;
  sFhHgCool = cool ? sFhHgCool + 1 : 0;
  // First step after ~6 s hot; further steps wait ~20 s so the GPU has time to cool.
  const int hotNeeded = sFhHgCur < sFhHgUser ? 10 : 3;
  float next = sFhHgCur;
  if (sFhHgHot >= hotNeeded && sFhHgCur > 1.0f) {
    next = sFhHgCur - 0.5f < 1.0f ? 1.0f : sFhHgCur - 0.5f;
  } else if (sFhHgCool >= 30 && sFhHgCur < sFhHgUser) {
    next = sFhHgCur + 0.5f > sFhHgUser ? sFhHgUser : sFhHgCur + 0.5f;
  }
  if (next != sFhHgCur) {
    __android_log_print(ANDROID_LOG_INFO, "foxhollow", "heat guard: scale %.2f -> %.2f (headroom %.2f)", sFhHgCur, next, h);
    fhApplyScale(next);
  }
}

__attribute__((visibility("default"))) void fhAdpfReportFrame(int64_t workNs) {
  fhHeatGuardFrame();
#ifndef __ANDROID__
  (void)workNs;
#else
  const int newFps = __atomic_exchange_n(&sFhPendingFps, 0, __ATOMIC_ACQ_REL);
  if (newFps > 0) {
    const long long per = __atomic_load_n(&sFhPendingPeriodNs, __ATOMIC_RELAXED);
    fhConfigSetFrameLimit(newFps, per);
    aurora_fh_set_frame_limit(newFps, per);
    if (sFhAdpfSess && sFhAdpfSetTarget) sFhAdpfSetTarget(sFhAdpfSess, 1000000000LL / newFps);
    __android_log_print(ANDROID_LOG_INFO, "foxhollow", "settings: %d fps (period %lld ns)", newFps, per);
  }
  if (!sFhAdpfTried) {
    sFhAdpfTried = 1;
    void* lib = dlopen("libandroid.so", RTLD_NOW | RTLD_LOCAL);
    if (!lib) return;
    typedef void* (*FnGetMgr)(void);
    typedef void* (*FnCreateSess)(void*, const int32_t*, size_t, int64_t);
    FnGetMgr getMgr = (FnGetMgr)dlsym(lib, "APerformanceHint_getManager");
    FnCreateSess createSess = (FnCreateSess)dlsym(lib, "APerformanceHint_createSession");
    sFhAdpfReport = (FhFnReportWork)dlsym(lib, "APerformanceHint_reportActualWorkDuration");
    sFhAdpfSetTarget = (int (*)(void*, int64_t))dlsym(lib, "APerformanceHint_updateTargetWorkDuration");
    if (!getMgr || !createSess || !sFhAdpfReport) return;
    void* mgr = getMgr();
    if (!mgr) return;
    int64_t targetNs = 16666667LL;
    int hz = fhConfigFrameLimit();
    if (hz >= 30 && hz <= 240) targetNs = 1000000000LL / hz;
    int32_t tids[1] = { (int32_t)gettid() };
    sFhAdpfSess = createSess(mgr, tids, 1, targetNs);
    __android_log_print(ANDROID_LOG_INFO, "foxhollow", "ADPF session %s (target %lld ns)", sFhAdpfSess ? "on" : "unavailable", (long long)targetNs);
  }
  if (sFhAdpfSess && workNs > 0) sFhAdpfReport(sFhAdpfSess, workNs);
#endif
}

int gameMain(int argc, char** argv);
void foxhollowFramePumpInit(void);

typedef struct FoxhollowDiscMapping {
  char gameName[4];
  unsigned char revision;
  const char* label;
} FoxhollowDiscMapping;

static const FoxhollowDiscMapping sDiscMappings[] = {
    {{'G', 'S', 'A', 'E'}, 0, "USA 1.0"},
    {{'G', 'S', 'A', 'E'}, 1, "USA 1.1"},
    {{'G', 'S', 'A', 'J'}, 0, "Japan 1.0"},
    {{'G', 'S', 'A', 'P'}, 0, "Europe 1.0"},
    {{'G', 'S', 'A', 'P'}, 1, "Europe 1.1"},
};

static const FoxhollowDiscMapping* disc_mapping(const DVDDiskID* id) {
  if (id == NULL || memcmp(id->company, "01", sizeof(id->company)) != 0 || id->diskNumber != 0) {
    return NULL;
  }

  for (size_t i = 0; i < sizeof(sDiscMappings) / sizeof(sDiscMappings[0]); i++) {
    const FoxhollowDiscMapping* mapping = &sDiscMappings[i];
    if (memcmp(id->gameName, mapping->gameName, sizeof(id->gameName)) == 0 && id->gameVersion == mapping->revision) {
      return mapping;
    }
  }

  return NULL;
}

static void log_callback(AuroraLogLevel level, const char* module, const char* message, unsigned int len) {
  const char* levelStr;
  FILE* out = stdout;
  switch (level) {
  case LOG_DEBUG:
    levelStr = "DEBUG";
    break;
  case LOG_INFO:
    levelStr = "INFO";
    break;
  case LOG_WARNING:
    levelStr = "WARNING";
    break;
  case LOG_ERROR:
    levelStr = "ERROR";
    out = stderr;
    break;
  case LOG_FATAL:
    levelStr = "FATAL";
    out = stderr;
    break;
  }
  __android_log_print(ANDROID_LOG_INFO, "foxhollow", "[%s] %s: %s", levelStr, module, message); fprintf(out, "[%s] %s: %s\n", levelStr, module, message);
#ifdef _WIN32
  if (level >= LOG_WARNING) {
    extern void fhPcNote(const char* what, int stack);
    fhPcNote(message, level == LOG_FATAL);
  }
#endif
  if (level == LOG_FATAL) {
    fflush(out);
    abort();
  }
}

static const char* disc_path(int argc, char* argv[]) {
  if (argc > 1) {
    return argv[1];
  }
  const char* d = getenv("FOXHOLLOW_DISC"); if (d && d[0]) return d;
#ifdef __ANDROID__
  return "/storage/emulated/0/pocket-hollow/game.iso";
#else
  { static char p[1100]; const char* base = SDL_GetBasePath(); snprintf(p, sizeof(p), "%sgame.iso", base ? base : ""); return p; }
#endif
}

static int texture_dumps_enabled(void) {
  const char* value = getenv("FOXHOLLOW_TEXTURE_DUMPS");
  if (value == NULL || value[0] == '\0') {
    return 0;
  }
  return strcmp(value, "0") != 0 && strcmp(value, "false") != 0 && strcmp(value, "off") != 0;
}

static const char* shader_cache_path(void) {
  const char* path = getenv("FOXHOLLOW_SHADER_CACHE");
  if (path == NULL || path[0] == '\0') {
    return NULL;
  }
  return path;
}

static const char* prepare_directory(const char* path) {
  if (path == NULL) {
    return NULL;
  }
  if (!SDL_CreateDirectory(path)) {
    __android_log_print(ANDROID_LOG_ERROR, "foxhollow", "foxhollow: failed to create directory %s: %s\n", path, SDL_GetError());
    return NULL;
  }
  return path;
}

#ifndef __ANDROID__
/* PC: settings and saves live in a "userdata" folder next to the exe. Values already in the environment win. */
static void fhPcEnvDefault(const char* name, const char* value) {
  const char* cur = getenv(name);
  if (cur == NULL || cur[0] == '\0') {
#ifdef _WIN32
    _putenv_s(name, value);
#else
    setenv(name, value, 0);
#endif
  }
}
void fhPcLoadSettingsEnv(const char* userDir);
int fhPcWantsLauncher(int argc);
int fhPcLauncherRun(int argc, char** argv);
void fhPcInit(void);
#endif
int main(int argc, char* argv[]) {
#ifndef __ANDROID__
  {
    static char user[1024], cache[1100];
    const char* base = SDL_GetBasePath();
    snprintf(user, sizeof(user), "%suserdata", base ? base : "");
    snprintf(cache, sizeof(cache), "%s/cache", user);
    fhPcEnvDefault("FOXHOLLOW_USER_DIR", user);
    SDL_CreateDirectory(getenv("FOXHOLLOW_USER_DIR"));
    fhPcLoadSettingsEnv(getenv("FOXHOLLOW_USER_DIR"));
#ifdef _WIN32
    { extern void fhPcNoteStart(void); fhPcNoteStart(); }
#endif
    fhPcEnvDefault("FOXHOLLOW_CACHE_DIR", cache);
    fhPcEnvDefault("FOXHOLLOW_SCREEN_STYLE", "wide");
  }
#else
        setpriority(PRIO_PROCESS, 0, -19);
        // Power: keep the game threads (which inherit this) off the highest-clocked cluster. The game needs
        // ~15% of one core per thread; the prime cores ran at full clock for it and were the main heat source.
        // Any phone with a single cluster (or unreadable cpufreq) keeps every core.
        {
          int nCpu = (int)sysconf(_SC_NPROCESSORS_CONF);
          long maxF[64]; long top = 0, low = 0;
          if (nCpu > 64) nCpu = 64;
          for (int c = 0; c < nCpu; ++c) {
            char path[96]; maxF[c] = 0;
            snprintf(path, sizeof(path), "/sys/devices/system/cpu/cpu%d/cpufreq/cpuinfo_max_freq", c);
            FILE* f = fopen(path, "r");
            if (f) { if (fscanf(f, "%ld", &maxF[c]) != 1) maxF[c] = 0; fclose(f); }
            if (maxF[c] > top) top = maxF[c];
            if (maxF[c] > 0 && (low == 0 || maxF[c] < low)) low = maxF[c];
          }
          const char* fps = getenv("FOXHOLLOW_FRAME_LIMIT");
          const int fast = fps != NULL && atoi(fps) >= 90;  // 90/120 fps needs the fast cores too
          if (!fast && top > 0 && low > 0 && low < top) {
            cpu_set_t set; CPU_ZERO(&set); int n = 0;
            for (int c = 0; c < nCpu; ++c) if (maxF[c] > 0 && maxF[c] < top) { CPU_SET(c, &set); ++n; }
            if (n > 0) sched_setaffinity(0, sizeof(set), &set);
            __android_log_print(ANDROID_LOG_INFO, "foxhollow", "power: game threads use %d of %d cores (prime cluster excluded)", n, nCpu);
          }
        }
        setenv("FOXHOLLOW_USER_DIR", "/storage/emulated/0/pocket-hollow", 0); setenv("FOXHOLLOW_CACHE_DIR", "/storage/emulated/0/pocket-hollow/cache", 0); setenv("FOXHOLLOW_FULLSCREEN", "1", 0); setenv("FOXHOLLOW_BACKEND", "vulkan", 0); setenv("FOXHOLLOW_SCREEN_STYLE", "wide", 0);
#endif
  const char* disc;
  fhInstallCrashHandler();
  disc = disc_path(argc, argv);
  const FoxhollowDiscMapping* mapping;
  const int revision = fhConfigRevision();
  if (revision < 0) {
    __android_log_print(ANDROID_LOG_ERROR, "foxhollow", "foxhollow: FOXHOLLOW_REV must be 0 or 1\n");
    return 1;
  }
  if (!disc) {
    __android_log_print(ANDROID_LOG_ERROR, "foxhollow", "usage: foxhollow <path-to-disc.iso|rvz>\n(or set FOXHOLLOW_DISC)\n");
    return 1;
  }

  const AuroraConfig config = {
      .appName = "Pocket-Hollow",
      .userPath = prepare_directory(fhConfigUserPath()),
      .cachePath = prepare_directory(fhConfigCachePath()),
      .resourcesPath = NULL,
      .desiredBackend = fhConfigBackend(),
        .msaa = 1, /* not 4: the game copies the depth buffer to textures, which fails from a multisampled target */
      .logCallback = &log_callback,
      .vsync = fhConfigVsync() != 0,
#ifndef __ANDROID__
      .startFullscreen = fhConfigFullscreen() != 0 && !fhPcWantsLauncher(argc),
#else
      .startFullscreen = fhConfigFullscreen() != 0,
#endif
      .allowTextureDumps = texture_dumps_enabled() != 0,
#ifndef __ANDROID__
      .windowWidth = 1600,
      .windowHeight = 900,
#endif
      .windowPosX = SDL_WINDOWPOS_CENTERED,
      .windowPosY = SDL_WINDOWPOS_CENTERED,
      .mem1Size = 128 * 1024 * 1024,
      .mem2Size = ARAM_DEFAULT_SIZE,
  };
  const AuroraInfo info = aurora_initialize(argc, argv, &config);

  AuroraSetViewportPolicy(AURORA_VIEWPORT_FIT);
  AuroraSetDisplayAspect(fhConfigDisplayAspect());
  VISetFrameBufferScale(fhConfigRenderScale());

#ifndef __ANDROID__
  /* PC: the launcher runs here, before the disc is opened. It can change the disc and the settings. */
  fhPcInit();
  if (!fhPcLauncherRun(argc, argv)) {
    aurora_shutdown();
    return 0;
  }
  disc = disc_path(argc, argv);
  AuroraSetDisplayAspect(fhConfigDisplayAspect());
#endif
  if (!aurora_dvd_open(disc)) {
    __android_log_print(ANDROID_LOG_ERROR, "foxhollow", "foxhollow: failed to open disc image: %s\n", disc);
    aurora_shutdown();
    return 1;
  }

  mapping = disc_mapping(DVDGetCurrentDiskID());
  if (mapping == NULL) {
    const DVDDiskID* id = DVDGetCurrentDiskID();
    __android_log_print(ANDROID_LOG_ERROR, "foxhollow", "foxhollow: unsupported disc %.4s%.2s revision %u, disc %u\n", id->gameName, id->company,
            id->gameVersion, id->diskNumber);
    aurora_dvd_close();
    aurora_shutdown();
    return 1;
  }
  __android_log_print(ANDROID_LOG_INFO, "foxhollow", "foxhollow: using %s disc with the GSAE01 asset mapping and USA 1.%d code\n", mapping->label,
          revision);

  fhModsInit(argc, argv, info.userPath);

  extern void aurora_dvd_preload_full_iso(void);
  /* Stream ISO from storage to keep RAM usage low */
#ifndef __ANDROID__
  { extern int fhPcWaitShaders(void); if (!fhPcWaitShaders()) { fhModsShutdown(); aurora_dvd_close(); aurora_shutdown(); return 0; } }
#endif
  if (!fhSplashRun()) {
    fhModsShutdown();
    aurora_dvd_close();
    aurora_shutdown();
    return 0;
  }

  foxhollowFramePumpInit();
  return gameMain(argc, argv);
}

