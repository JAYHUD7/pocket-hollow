#ifndef FOXHOLLOW_CONFIG_H_
#define FOXHOLLOW_CONFIG_H_

#include <aurora/aurora.h>
#include <dolphin/types.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
  FH_SCREEN_STYLE_AUTO = 0,
  FH_SCREEN_STYLE_NARROW,
  FH_SCREEN_STYLE_20X9,
  FH_SCREEN_STYLE_WIDE
} FhScreenStyle;

FhScreenStyle fhConfigScreenStyle(void);
int fhConfigScreenStyleIsForced(void);
int fhConfigScreenStyleIsWide(void);
f32 fhConfigDisplayAspect(void);
int fhConfigFullscreen(void);
int fhConfigVsync(void);
int fhConfigFrameLimit(void);
long long fhConfigFramePeriodNs(void);
void fhConfigSetFrameLimit(int limit, long long periodNs);
f32 fhConfigRenderScale(void);
AuroraBackend fhConfigBackend(void);
int fhConfigRevision(void);
int fhConfigLanguage(void);
const char* fhConfigMemoryCardPath(void);
const char* fhConfigAutosavePath(void);
const char* fhConfigUserPath(void);
const char* fhConfigCachePath(void);

#ifdef __cplusplus
}
#endif

#endif /* FOXHOLLOW_CONFIG_H_ */

#ifdef __cplusplus
extern "C" {
#endif
void fhConfigPollLive(void);
int fhConfigAmethystChar(void);
int fhConfigAmValue(int idx);
/* AUDIO tab: separate volumes for groups of sound effects, in percent */
#define FH_SFX_USER_WORLD 0
#define FH_SFX_USER_PLAYER 1
#define FH_SFX_USER_TRICKY 2
#define FH_SFX_USER_ENEMY 3
#define FH_SFX_USER_MENU 4
#define FH_SFX_USER_COUNT 5
extern int gFhSfxUserPct[FH_SFX_USER_COUNT];
extern int gFhSfxUserGen; /* changes whenever a volume is changed */
void fhAudioSetUserVolumes(int master, int music, int voices, int effects, const int* sfxPct);
#define FH_CHEAT_INF_HEALTH 13
#define FH_CHEAT_INF_MAGIC 14
#define FH_CHEAT_MAX_SCARABS 15
#define FH_CHEAT_TRICKY_FULL 16
#define FH_CHEAT_SPEED 17
#define FH_CHEAT_MOON_JUMP 18
#define FH_OPT_FAST_TEXT 19
#define FH_OPT_SKIP_CUTSCENE 20
#define FH_MOD_DAMAGE_TAKEN 21
#define FH_MOD_ONE_HIT_KILL 22
#define FH_MOD_UNLOCK_ALL 23
#define FH_CHEAT_MAX_RESOURCES 28
#define FH_OPT_CLIMB_SPEED 29
#define FH_MOD_RESPAWN_DELAY 30
#define FH_OPT_KRYSTAL_CUTSCENE_FOX 31
#define FH_MOD_EASY_OVERHEAD 32
#define FH_CHEAT_PERFECT_FEAR 33
#define FH_CHEAT_EASY_FLAME 34
#define FH_CHEAT_ARWING_INV 35
#define FH_CHEAT_OFP_STRAIGHT 36
#define FH_CHEAT_MAX_FUEL 37
#define FH_OPT_ARWING_FOV 41 /* steps of +5 degrees */
#define FH_OPT_NO_HEAT_WAVES 40 /* 1 = no full-screen heat haze */
#define FH_ACH_COUNTER_KILLS 0
#define FH_ACH_COUNTER_DEATHS 1
#define FH_ACH_COUNTER_TRICKY_FED 2
#define FH_ACH_COUNTER_COUNT 8
int fhAchUnlock(int id);
int fhAchIsUnlocked(int id);
void fhAchCount(int counter);
int fhAchCounter(int counter);
int fhCheatsActive(void);
int fhConfigTakePendingScreenStyle(void); /* 1 if the aspect ratio was just changed live */
/* Gyro aiming: virtual stick offset (-1..1, +x = right, +y = same as stick up) from the phone's gyroscope.
   Call only from aim/flight controls; re-centers automatically when a new aim session starts. */
void fhGyroAim(float* outX, float* outY);
/* Cheat-earned achievements: conditions that became true while cheats were on are remembered (persisted)
   and only award after that condition has gone false and come back legitimately. */
void fhAchBlock(unsigned long long conditionMask);
void fhAchAward(unsigned long long conditionMask);
int fhConfigKrystalSwap(void);
int fhConfigFreeCamera(void);
int fhConfigCMenuBtn(void);
int fhConfigFreeCamBtn(void);
int fhConfigCam360SensPct(void);
int fhCMenuReqActive(void);
void fhCMenuReqClear(void);
int fhCMenuIsOpenNow(void);
int fhConfigFovBoost(void);
void fhConfigSetEnhance(int drawDistPct, int shadowHigh);
float fhConfigDrawDistScale(void);
int fhConfigShadowHigh(void);
int fhConfigInvertCamY(void);
int fhConfigInvertCamX(void);
int fhConfigInvertStaffAimY(void);
int fhConfigInvertArwingY(void);
int fhConfigGalleryOpen(void);
int fhConfigAudioMuted(void);
int fhConfigDebugOverlay(void);
#ifdef __cplusplus
}
#endif

extern void* gFhPlayerObj;
void fhKrystalSwapUpdate(void* obj);
int fhKrystalIsActive(void* obj);
