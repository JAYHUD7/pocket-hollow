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
#define FH_AM_CFG_COUNT 40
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
int fhConfigAmValue(int idx) {
  if (idx < 0 || idx >= FH_AM_CFG_COUNT) return 0;
  fhConfigPollLive();
  return sAmCfg[idx];
}
int fhConfigAmethystChar(void) { fhConfigPollLive(); return sAmCfg[0]; }
int fhConfigFreeCamera(void) { fhConfigPollLive(); return sAmCfg[1]; }
int fhConfigCMenuBtn(void) { fhConfigPollLive(); return sAmCfg[2]; }
int fhConfigFreeCamBtn(void) { fhConfigPollLive(); return sAmCfg[3]; }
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
#ifdef __ANDROID__
#include <jni.h>
JNIEXPORT void JNICALL Java_dev_foxhollow_android_FoxhollowActivity_nativeOnR3Pressed(JNIEnv* e, jclass c) { (void)e; (void)c; gFhR3Pressed = 1; }
JNIEXPORT void JNICALL Java_dev_foxhollow_android_FoxhollowActivity_nativeSetFreeCamActive(JNIEnv* e, jclass c, jint v) { (void)e; (void)c; gFhFreeCamActive = v; }
#endif
volatile int gFhMoonHeld = 0;
#ifdef __ANDROID__
JNIEXPORT void JNICALL Java_dev_foxhollow_android_FoxhollowActivity_nativeSetMoonHeld(JNIEnv* e, jclass c, jint v) { (void)e; (void)c; gFhMoonHeld = v; }
#endif


static volatile int gFhDirectKrystal = -1;
int fhConfigKrystalSwap(void) { if (gFhDirectKrystal >= 0) return gFhDirectKrystal; fhConfigPollLive(); return sAmCfg[12]; }
#ifdef __ANDROID__
JNIEXPORT void JNICALL Java_dev_foxhollow_android_FoxhollowActivity_nativeSetKrystalSwap(JNIEnv* e, jclass c, jint v) { (void)e; (void)c; gFhDirectKrystal = (v != 0) ? 1 : 0; }
#endif

static unsigned long long sAchMask;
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
  fclose(f);
}
static void fhAchSave(void) {
  if (!sAchLoaded || !sHasUserPath) return;
  char p[1100], t[1100];
  snprintf(p, sizeof(p), "%s/achievements.dat", sUserPath);
  snprintf(t, sizeof(t), "%s/achievements.tmp", sUserPath);
  FILE* f = fopen(t, "w");
  if (!f) return;
  fprintf(f, "%llx", sAchMask);
  for (int i = 0; i < FH_ACH_COUNTER_COUNT; i++) fprintf(f, " %d", sAchCounters[i]);
  fputc('\n', f);
  fclose(f);
  rename(t, p);
  sAchDirty = 0;
}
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
  sAchCounters[counter]++;
  sAchDirty = 1;
}
int fhAchCounter(int counter) {
  fhAchLoad();
  if (counter < 0 || counter >= FH_ACH_COUNTER_COUNT) return 0;
  if (sAchDirty) fhAchSave();
  return sAchCounters[counter];
}
int fhCheatsActive(void) {
  static const int ids[] = {FH_CHEAT_INF_HEALTH, FH_CHEAT_INF_MAGIC, FH_CHEAT_MAX_SCARABS, FH_CHEAT_TRICKY_FULL,
                            FH_CHEAT_SPEED, FH_CHEAT_MOON_JUMP, FH_MOD_ONE_HIT_KILL, FH_MOD_UNLOCK_ALL, FH_CHEAT_MAX_RESOURCES,
                            FH_CHEAT_PERFECT_FEAR, FH_CHEAT_EASY_FLAME, FH_CHEAT_ARWING_INV, FH_CHEAT_OFP_STRAIGHT, FH_CHEAT_MAX_FUEL};
  for (unsigned i = 0; i < sizeof(ids) / sizeof(ids[0]); i++)
    if (fhConfigAmValue(ids[i]) != 0) return 1;
  return 0;
}

void* gFhPlayerObj = NULL;
