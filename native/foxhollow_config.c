#include "foxhollow_config.h"

#include <stdlib.h>
#include <string.h>

#define FH_ASPECT_NARROW (4.0f / 3.0f)
#define FH_ASPECT_WIDE (16.0f / 9.0f)
#define FH_ASPECT_20X9 (20.0f / 9.0f)
#define FH_DEFAULT_FRAME_LIMIT 60

static int sLoaded;
static FhScreenStyle sScreenStyle = FH_SCREEN_STYLE_WIDE;
static int sFullscreen;
static int sVsync = 1;
static int sFrameLimit = FH_DEFAULT_FRAME_LIMIT;
static f32 sRenderScale = 3.0f;
static AuroraBackend sBackend = BACKEND_VULKAN;
static int sRevision;
static int sLanguage = -1;
static char sMemoryCardPath[1024];
static int sHasMemoryCardPath;
static char sAutosavePath[1024];
static int sHasAutosavePath;
static char sUserPath[1024];
static int sHasUserPath;
static char sCachePath[1024];
static int sHasCachePath;

static int read_flag(const char* name, int fallback) {
  const char* value = getenv(name);
  if (value == NULL || value[0] == '\0') {
    return fallback;
  }
  if (strcmp(value, "0") == 0 || strcmp(value, "false") == 0 || strcmp(value, "off") == 0) {
    return 0;
  }
  return 1;
}

static int read_path(const char* name, char* out, size_t capacity) {
  const char* value = getenv(name);
  size_t length;
  if (value == NULL || value[0] == '\0') {
    return 0;
  }
  length = strlen(value);
  if (length + 1 >= capacity) {
    return 0;
  }
  memcpy(out, value, length);
  out[length] = '\0';
  return 1;
}

static int parse_language(const char* value) {
  static const char* const codes[] = {"en", "fr", "de", "it", NULL, "es"};
  size_t i;
  if (value == NULL || value[0] == '\0') {
    return -1;
  }
  for (i = 0; i < sizeof(codes) / sizeof(codes[0]); i++) {
    if (codes[i] != NULL && strcmp(value, codes[i]) == 0) {
      return (int)i;
    }
  }
  return -1;
}

static AuroraBackend parse_backend(const char* value) {
  static const struct {
    const char* name;
    AuroraBackend backend;
  } backends[] = {
      {"auto", BACKEND_AUTO},         {"d3d11", BACKEND_D3D11},   {"d3d12", BACKEND_D3D12},
      {"metal", BACKEND_METAL},       {"vulkan", BACKEND_VULKAN}, {"opengl", BACKEND_OPENGL},
      {"opengles", BACKEND_OPENGLES}, {"webgpu", BACKEND_WEBGPU}, {"null", BACKEND_NULL},
  };
  size_t i;
  if (value == NULL || value[0] == '\0') {
    return BACKEND_AUTO;
  }
  for (i = 0; i < sizeof(backends) / sizeof(backends[0]); i++) {
    if (strcmp(value, backends[i].name) == 0) {
      return backends[i].backend;
    }
  }
  return BACKEND_AUTO;
}

static void load(void) {
  const char* style;
  const char* frameLimit;
  const char* revision;
  const char* renderScale;

  if (sLoaded) {
    return;
  }
  sLoaded = 1;

  style = getenv("FOXHOLLOW_SCREEN_STYLE");
  if (style != NULL) {
    if (strcmp(style, "wide") == 0) {
      sScreenStyle = FH_SCREEN_STYLE_WIDE;
    } else if (strcmp(style, "20x9") == 0) {
      sScreenStyle = FH_SCREEN_STYLE_20X9;
    } else if (strcmp(style, "narrow") == 0) {
      sScreenStyle = FH_SCREEN_STYLE_NARROW;
    }
  }

  sFullscreen = read_flag("FOXHOLLOW_FULLSCREEN", 0);
  sVsync = read_flag("FOXHOLLOW_VSYNC", 1);

  revision = getenv("FOXHOLLOW_REV");
  if (revision != NULL && revision[0] != '\0') {
    if (strcmp(revision, "0") == 0) {
      sRevision = 0;
    } else if (strcmp(revision, "1") == 0) {
      sRevision = 1;
    } else {
      sRevision = -1;
    }
  }

  sLanguage = parse_language(getenv("FOXHOLLOW_LANGUAGE"));
  sBackend = parse_backend(getenv("FOXHOLLOW_RENDERER"));

  sHasMemoryCardPath = read_path("FOXHOLLOW_MEMORY_CARD", sMemoryCardPath, sizeof(sMemoryCardPath));
  sHasAutosavePath = read_path("FOXHOLLOW_AUTOSAVE", sAutosavePath, sizeof(sAutosavePath));
  sHasUserPath = read_path("FOXHOLLOW_USER_DIR", sUserPath, sizeof(sUserPath));
  sHasCachePath = read_path("FOXHOLLOW_CACHE_DIR", sCachePath, sizeof(sCachePath));

  frameLimit = getenv("FOXHOLLOW_FRAME_LIMIT");
  if (frameLimit != NULL && frameLimit[0] != '\0') {
    sFrameLimit = atoi(frameLimit);
    if (sFrameLimit < 0) {
      sFrameLimit = FH_DEFAULT_FRAME_LIMIT;
    }
  }

  renderScale = getenv("FOXHOLLOW_RENDER_SCALE");
  if (renderScale != NULL && renderScale[0] != '\0') {
    sRenderScale = (f32)atof(renderScale);
    if (sRenderScale < 0.0f) {
      sRenderScale = 0.0f;
    }
  }
}

FhScreenStyle fhConfigScreenStyle(void) {
  load();
  return sScreenStyle;
}

int fhConfigScreenStyleIsForced(void) {
    return 0;
}

int fhConfigScreenStyleIsWide(void) { FhScreenStyle st = fhConfigScreenStyle(); return st == FH_SCREEN_STYLE_WIDE || st == FH_SCREEN_STYLE_20X9; }

f32 fhConfigDisplayAspect(void) {
  switch (fhConfigScreenStyle()) {
  case FH_SCREEN_STYLE_WIDE:
    return FH_ASPECT_WIDE;
  case FH_SCREEN_STYLE_20X9:
    return FH_ASPECT_20X9;
  case FH_SCREEN_STYLE_NARROW:
    return FH_ASPECT_NARROW;
  default:
    return FH_ASPECT_WIDE;
  }
}

/* PC launcher: settings changed before the game starts, read the environment again. */
void fhConfigReload(void) {
  sLoaded = 0;
}

int fhConfigFullscreen(void) {
  load();
  return sFullscreen;
}

int fhConfigVsync(void) {
  load();
  return sVsync;
}

int fhConfigFrameLimit(void) {
  load();
  return sFrameLimit;
}

/* Exact frame period in ns (0 = 1 s / limit). Lets the limiter follow a display's real refresh rate (143.86 Hz, ...). */
static long long sFramePeriodNs;
long long fhConfigFramePeriodNs(void) {
  load();
  if (sFrameLimit <= 0) return 0;
  return sFramePeriodNs > 0 ? sFramePeriodNs : 1000000000LL / sFrameLimit;
}
/* Live change from the PC menu / launcher. */
void fhConfigSetFrameLimit(int limit, long long periodNs) {
  load();
  sFrameLimit = limit < 0 ? FH_DEFAULT_FRAME_LIMIT : limit;
  sFramePeriodNs = periodNs > 0 ? periodNs : 0;
}

f32 fhConfigRenderScale(void) {
  load();
  return sRenderScale;
}

AuroraBackend fhConfigBackend(void) {
  load();
  return sBackend;
}

int fhConfigRevision(void) {
  load();
  return sRevision;
}

int fhConfigLanguage(void) {
  load();
  return sLanguage;
}

const char* fhConfigMemoryCardPath(void) {
  load();
  return sHasMemoryCardPath ? sMemoryCardPath : NULL;
}

const char* fhConfigAutosavePath(void) {
  load();
  return sHasAutosavePath ? sAutosavePath : NULL;
}

const char* fhConfigUserPath(void) {
  load();
  return sHasUserPath ? sUserPath : NULL;
}

const char* fhConfigCachePath(void) {
  load();
  return sHasCachePath ? sCachePath : NULL;
}

#include <stdio.h>
#ifdef _WIN32
#include <SDL3/SDL_mutex.h>
#include <SDL3/SDL_thread.h>
#endif
#define FH_AM_CFG_COUNT 42
static int sAmCfg[FH_AM_CFG_COUNT];
static unsigned int sAmPollTick;
void fhConfigPollLive(void) {
  load();
  if ((sAmPollTick++ & 15u) != 0u) return;
  if (!sHasUserPath) return;
  char p[1100];
  snprintf(p, sizeof(p), "%s/amethyst_live.cfg", sUserPath);
  FILE* f = fopen(p, "r");
  if (!f) return;
  int v[FH_AM_CFG_COUNT];
  int n = 0;
  while (n < FH_AM_CFG_COUNT && fscanf(f, "%d", &v[n]) == 1) n++;
  if (n >= 12) {
    for (int i = 0; i < 12; i++) sAmCfg[i] = v[i];
    sAmCfg[12] = (n >= 13 && v[12] != 0) ? 1 : 0;
    for (int i = 13; i < FH_AM_CFG_COUNT; i++) sAmCfg[i] = (i < n) ? v[i] : 0;
  }
  fclose(f);
}
// Cheats and helper mods are off while Hard Mode is on (vanilla, no cheese) (e.g. Infinite Health can't block a hit bigger than the health bar anyway).
static int fh_is_cheat(int idx) {
  switch (idx) {
  case FH_CHEAT_INF_HEALTH: case FH_CHEAT_INF_MAGIC: case FH_CHEAT_MAX_SCARABS: case FH_CHEAT_TRICKY_FULL:
  case FH_CHEAT_SPEED: case FH_CHEAT_MOON_JUMP: case FH_CHEAT_MAX_RESOURCES: case FH_CHEAT_PERFECT_FEAR:
  case FH_CHEAT_EASY_FLAME: case FH_CHEAT_ARWING_INV: case FH_CHEAT_OFP_STRAIGHT: case FH_CHEAT_MAX_FUEL: case FH_OPT_CLIMB_SPEED:
  /* Hard Mode is vanilla: the MODS-tab helpers are off too */
  case FH_MOD_ONE_HIT_KILL: case FH_MOD_UNLOCK_ALL: case FH_MOD_RESPAWN_DELAY: case FH_MOD_EASY_OVERHEAD: return 1;
  default: return 0;
  }
}
int fhConfigAmValue(int idx) {
  if (idx < 0 || idx >= FH_AM_CFG_COUNT) return 0;
  fhConfigPollLive();
  if (sAmCfg[FH_MOD_DAMAGE_TAKEN] != 0 && fh_is_cheat(idx)) return 0;
  return sAmCfg[idx];
}
int fhConfigAmethystChar(void) { fhConfigPollLive(); return sAmCfg[0]; }
int fhConfigFreeCamera(void) { fhConfigPollLive(); return sAmCfg[1]; }
int fhConfigCMenuBtn(void) { fhConfigPollLive(); return sAmCfg[2]; }
int fhConfigFreeCamBtn(void) { fhConfigPollLive(); return sAmCfg[3]; }
/* 360 cam turn speed in percent (Extra Options > Camera > 360° Cam Sensitivity, slot 39; 0 = Default). */
int fhConfigCam360SensPct(void) { static const int k[] = {100, 50, 75, 125, 150, 200, 250, 300}; fhConfigPollLive(); int v = sAmCfg[39]; return (v >= 0 && v < 8) ? k[v] : 100; }
/* PC visual extras: draw distance multiplier (percent) and high quality shadows. Defaults = the original game. */
static int sFhDrawDistPct = 100, sFhShadowHigh = 0;
void fhConfigSetEnhance(int drawDistPct, int shadowHigh) { sFhDrawDistPct = drawDistPct < 100 ? 100 : drawDistPct; sFhShadowHigh = shadowHigh != 0; }
float fhConfigDrawDistScale(void) { return (float)sFhDrawDistPct / 100.0f; }
int fhConfigShadowHigh(void) { return sFhShadowHigh; }
int fhConfigFovBoost(void) { fhConfigPollLive(); return sAmCfg[4]; }
int fhConfigInvertCamY(void) { fhConfigPollLive(); return sAmCfg[5]; }
int fhConfigInvertCamX(void) { fhConfigPollLive(); return sAmCfg[6]; }
int fhConfigInvertStaffAimY(void) { fhConfigPollLive(); return sAmCfg[7]; }
int fhConfigInvertArwingY(void) { fhConfigPollLive(); return sAmCfg[8]; }
int fhConfigGalleryOpen(void) { fhConfigPollLive(); return sAmCfg[9]; }
int fhConfigAudioMuted(void) { fhConfigPollLive(); return sAmCfg[10]; }
int fhConfigDebugOverlay(void) { fhConfigPollLive(); return sAmCfg[11]; }

volatile int gFhR3Pressed = 0;
volatile int gFhFreeCamActive = 0;
#include "fh_jni_shim.h"
#if 1
JNIEXPORT void JNICALL Java_dev_foxhollow_android_FoxhollowActivity_nativeOnR3Pressed(JNIEnv* e, jclass c) { (void)e; (void)c; gFhR3Pressed = 1; }
JNIEXPORT void JNICALL Java_dev_foxhollow_android_FoxhollowActivity_nativeSetFreeCamActive(JNIEnv* e, jclass c, jint v) { (void)e; (void)c; gFhFreeCamActive = v; }
#endif
volatile int gFhMoonHeld = 0;
#if 1
JNIEXPORT void JNICALL Java_dev_foxhollow_android_FoxhollowActivity_nativeSetMoonHeld(JNIEnv* e, jclass c, jint v) { (void)e; (void)c; gFhMoonHeld = v; }
#endif


/* Live aspect ratio from the in-game menu: 0 = 16:9, 1 = 20:9, 2 = 4:3 (launcher "o1" order). The JNI call only
   records it; fhConfigTakePendingScreenStyle() applies it on the game thread. */
static volatile int sPendingScreenStyle = -1;
int fhConfigTakePendingScreenStyle(void) {
  int v = sPendingScreenStyle;
  if (v < 0) return 0;
  sPendingScreenStyle = -1;
  load();
  sScreenStyle = v == 1 ? FH_SCREEN_STYLE_20X9 : (v == 2 ? FH_SCREEN_STYLE_NARROW : FH_SCREEN_STYLE_WIDE);
  return 1;
}
#if 1
JNIEXPORT void JNICALL Java_dev_foxhollow_android_FoxhollowActivity_nativeSetScreenStyle(JNIEnv* e, jclass c, jint v) { (void)e; (void)c; sPendingScreenStyle = (v >= 0 && v <= 2) ? v : 0; }
#endif
static volatile int gFhDirectKrystal = -1;
int fhConfigKrystalSwap(void) { if (gFhDirectKrystal >= 0) return gFhDirectKrystal; fhConfigPollLive(); return sAmCfg[12]; }
#if 1
JNIEXPORT void JNICALL Java_dev_foxhollow_android_FoxhollowActivity_nativeSetKrystalSwap(JNIEnv* e, jclass c, jint v) { (void)e; (void)c; gFhDirectKrystal = (v != 0) ? 1 : 0; }
#endif

static unsigned long long sAchMask;
static unsigned long long sAchBlocked; /* achievements whose condition was met with cheats on */
static int sAchCounters[FH_ACH_COUNTER_COUNT];
static int sAchLoaded;
static int sAchDirty;
static void fhAchLoad(void) {
  if (sAchLoaded) return;
  load();
  if (!sHasUserPath) return;
  sAchLoaded = 1;
  char p[1100];
  snprintf(p, sizeof(p), "%s/achievements.dat", sUserPath);
  FILE* f = fopen(p, "r");
  if (!f) return;
  unsigned long long m = 0;
  if (fscanf(f, "%llx", &m) == 1) sAchMask = m;
  for (int i = 0; i < FH_ACH_COUNTER_COUNT; i++) {
    int v;
    if (fscanf(f, "%d", &v) != 1) break;
    sAchCounters[i] = v;
  }
  if (fscanf(f, "%llx", &m) == 1) sAchBlocked = m;
  fclose(f);
}
#ifdef _WIN32
/* Written by a short-lived thread, so the disk never holds up a frame. Each writer takes the newest text, in turn. */
__declspec(dllimport) int __stdcall MoveFileExA(const char* from, const char* to, unsigned long flags);
static SDL_Mutex* sAchLock;
static char sAchText[512];
static int SDLCALL fhAchWriter(void* arg) {
  char p[1100], t[1100], text[sizeof(sAchText)];
  (void)arg;
  snprintf(p, sizeof(p), "%s/achievements.dat", sUserPath);
  snprintf(t, sizeof(t), "%s/achievements.tmp", sUserPath);
  SDL_LockMutex(sAchLock);
  memcpy(text, sAchText, sizeof(text));
  FILE* f = fopen(t, "w");
  if (f) {
    const int ok = fputs(text, f) >= 0;
    if (fclose(f) == 0 && ok) MoveFileExA(t, p, 1 /* replace: plain rename() never overwrites on Windows */);
  }
  SDL_UnlockMutex(sAchLock);
  return 0;
}
static void fhAchSave(void) {
  char text[sizeof(sAchText)];
  int n, i;
  if (!sAchLoaded || !sHasUserPath) return;
  if (!sAchLock) sAchLock = SDL_CreateMutex();
  n = snprintf(text, sizeof(text), "%llx", sAchMask);
  for (i = 0; i < FH_ACH_COUNTER_COUNT; i++) n += snprintf(text + n, sizeof(text) - n, " %d", sAchCounters[i]);
  snprintf(text + n, sizeof(text) - n, " %llx\n", sAchBlocked);
  SDL_LockMutex(sAchLock);
  memcpy(sAchText, text, sizeof(text));
  SDL_UnlockMutex(sAchLock);
  SDL_Thread* th = SDL_CreateThread(fhAchWriter, "achievements", NULL);
  if (th) SDL_DetachThread(th);
  else fhAchWriter(NULL);
  sAchDirty = 0;
}
#else
static void fhAchSave(void) {
  if (!sAchLoaded || !sHasUserPath) return;
  char p[1100], t[1100];
  snprintf(p, sizeof(p), "%s/achievements.dat", sUserPath);
  snprintf(t, sizeof(t), "%s/achievements.tmp", sUserPath);
  FILE* f = fopen(t, "w");
  if (!f) return;
  fprintf(f, "%llx", sAchMask);
  for (int i = 0; i < FH_ACH_COUNTER_COUNT; i++) fprintf(f, " %d", sAchCounters[i]);
  fprintf(f, " %llx", sAchBlocked);
  fputc('\n', f);
  fclose(f);
  rename(t, p);
  sAchDirty = 0;
}
#endif
int fhAchIsUnlocked(int id) {
  fhAchLoad();
  if (id < 0 || id >= 64) return 0;
  return (sAchMask >> id) & 1ull ? 1 : 0;
}
int fhAchUnlock(int id) {
  fhAchLoad();
  if (!sAchLoaded || id < 0 || id >= 64) return 0;
  if ((sAchMask >> id) & 1ull) return 0;
  sAchMask |= 1ull << id;
  fhAchSave();
  return 1;
}
void fhAchCount(int counter) {
  fhAchLoad();
  if (!sAchLoaded || counter < 0 || counter >= FH_ACH_COUNTER_COUNT) return;
  if (fhCheatsActive()) return; /* kills / Tricky feeding with cheats on don't count */
  sAchCounters[counter]++;
  sAchDirty = 1;
}
int fhAchCounter(int counter) {
  fhAchLoad();
  if (counter < 0 || counter >= FH_ACH_COUNTER_COUNT) return 0;
  if (sAchDirty) fhAchSave();
  return sAchCounters[counter];
}
void fhAchBlock(unsigned long long cond) {
  fhAchLoad();
  if (!sAchLoaded) return;
  const unsigned long long add = cond & ~sAchMask & ~sAchBlocked;
  if (add) {
    sAchBlocked |= add;
    fhAchSave();
  }
}
void fhAchAward(unsigned long long cond) {
  fhAchLoad();
  if (!sAchLoaded) return;
  /* A blocked condition that is no longer met (scarabs spent, a clean save loaded) can be earned again. */
  const unsigned long long cleared = sAchBlocked & ~cond;
  if (cleared) {
    sAchBlocked &= ~cleared;
    fhAchSave();
  }
  const unsigned long long award = cond & ~sAchBlocked & ~sAchMask;
  for (int id = 0; id < 64; id++)
    if ((award >> id) & 1ull) fhAchUnlock(id);
}
/* ---- Gyro aiming ----
   Java integrates the gyroscope into yaw/pitch angles (degrees, "phone as a window": turn right = +yaw,
   tilt top edge away = +pitch) and pushes them here. Aim code asks for an offset relative to where the
   phone pointed when the current aim session began; going past full deflection drags the reference
   along (ratchet), so drift never builds up. */
#include <time.h>
static volatile int sGyroOn, sGyroInvX, sGyroInvY;
static volatile float sGyroYaw, sGyroPitch, sGyroFullDeg = 20.0f;
static float sGyroRefYaw, sGyroRefPitch;
static double sGyroLastQuery;
#if 1
JNIEXPORT void JNICALL Java_dev_foxhollow_android_FoxhollowActivity_nativeSetGyro(JNIEnv* e, jclass c, jint on, jfloat yaw,
                                                                               jfloat pitch, jfloat fullDeg) {
  (void)e; (void)c;
  sGyroYaw = yaw;
  sGyroPitch = pitch;
  if (fullDeg > 1.0f) sGyroFullDeg = fullDeg;
  sGyroInvX = (on & 2) ? 1 : 0; /* bit0 = on, bit1 = invert X, bit2 = invert Y */
  sGyroInvY = (on & 4) ? 1 : 0;
  sGyroOn = (on & 1) ? 1 : 0;
}
#endif
extern unsigned int getNewInputs(int port);
static double fhNowSec(void) {
#ifdef _WIN32
  struct timespec ts;
  timespec_get(&ts, TIME_UTC);
  return (double)ts.tv_sec + ts.tv_nsec * 1e-9;
#else
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (double)ts.tv_sec + ts.tv_nsec * 1e-9;
#endif
}
static float fhGyroAxis(float angle, float* ref, float full) {
  float off = (angle - *ref) / full;
  if (off > 1.0f) { *ref = angle - full; off = 1.0f; }
  if (off < -1.0f) { *ref = angle + full; off = -1.0f; }
  return off;
}
void fhGyroAim(float* outX, float* outY) {
  *outX = 0.0f;
  *outY = 0.0f;
  if (!sGyroOn) return;
  const double now = fhNowSec();
  const float yaw = sGyroYaw, pitch = sGyroPitch, full = sGyroFullDeg;
  /* Left trigger (GC L, from a controller, touch or any remap) re-centers: a tap makes "here" the new center,
     holding it pauses gyro so the phone can be repositioned. Read raw so the game's own button masks don't hide it. */
  if (getNewInputs(0) & 0x0040u /* PAD_TRIGGER_L */) {
    sGyroRefYaw = yaw;
    sGyroRefPitch = pitch;
    sGyroLastQuery = now;
    return;
  }
  if (now - sGyroLastQuery > 0.25) {  /* new aim session: wherever the phone points now is center */
    sGyroRefYaw = yaw;
    sGyroRefPitch = pitch;
  }
  sGyroLastQuery = now;
  *outX = fhGyroAxis(yaw, &sGyroRefYaw, full);
  *outY = fhGyroAxis(pitch, &sGyroRefPitch, full);
  if (sGyroInvX) *outX = -*outX;
  if (sGyroInvY) *outY = -*outY;
}
/* Unlock All Abilities is tied to one save slot: a bitmask of marked slots in unlock_all_slots.cfg.
   A mark is only cleared when that slot starts a new file (which is the only way to reuse an erased slot). */
extern int fhQuickSaveCurrentSlot(void);
static int sUnlockSlots = -1;
static void fh_unlock_load(void) {
  if (sUnlockSlots >= 0) return;
  sUnlockSlots = 0;
  if (!sHasUserPath) return;
  char p[1100];
  snprintf(p, sizeof(p), "%s/unlock_all_slots.cfg", sUserPath);
  FILE* f = fopen(p, "r");
  if (!f) return;
  int v = 0;
  if (fscanf(f, "%d", &v) == 1) sUnlockSlots = v & 7;
  fclose(f);
}
int fhUnlockAllSlotGet(int slot) {
  if (slot < 0 || slot > 2) return 0;
  fh_unlock_load();
  return (sUnlockSlots >> slot) & 1;
}
void fhUnlockAllSlotSet(int slot, int on) {
  if (slot < 0 || slot > 2) return;
  fh_unlock_load();
  int m = on ? (sUnlockSlots | (1 << slot)) : (sUnlockSlots & ~(1 << slot));
  if (m == sUnlockSlots) return;
  sUnlockSlots = m;
  if (!sHasUserPath) return;
  char p[1100];
  snprintf(p, sizeof(p), "%s/unlock_all_slots.cfg", sUserPath);
  FILE* f = fopen(p, "w");
  if (f) { fprintf(f, "%d\n", m); fclose(f); }
}
int fhUnlockAllActive(void) { return fhUnlockAllSlotGet(fhQuickSaveCurrentSlot()); }

int fhCheatsActive(void) {
  static const int ids[] = {FH_CHEAT_INF_HEALTH, FH_CHEAT_INF_MAGIC, FH_CHEAT_MAX_SCARABS, FH_CHEAT_TRICKY_FULL,
                            FH_CHEAT_SPEED, FH_CHEAT_MOON_JUMP, FH_MOD_ONE_HIT_KILL, FH_CHEAT_MAX_RESOURCES,
                            FH_CHEAT_PERFECT_FEAR, FH_CHEAT_EASY_FLAME, FH_CHEAT_ARWING_INV, FH_CHEAT_OFP_STRAIGHT, FH_CHEAT_MAX_FUEL};
  for (unsigned i = 0; i < sizeof(ids) / sizeof(ids[0]); i++)
    if (fhConfigAmValue(ids[i]) != 0) return 1;
  return fhUnlockAllActive();
}

void* gFhPlayerObj = NULL;
