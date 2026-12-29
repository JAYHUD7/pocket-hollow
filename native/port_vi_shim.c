#include <errno.h>
#include <time.h>
#include <dolphin/types.h>
#include <dolphin/vi.h>
#include <aurora/aurora.h>
#include <aurora/dvd.h>
#include <aurora/event.h>
#include <SDL3/SDL_timer.h>
#include <stdlib.h>
#include "foxhollow_autosave.h"
#include "foxhollow_compat.h"
#include "foxhollow_config.h"
#include "foxhollow_mods.h"
#include "foxhollow_quit.h"
#include "foxhollow_splash.h"
#include "shim_log.h"

typedef void (*VIRetraceCallback)(u32 retraceCount);

#if defined(FOXHOLLOW_DEBUG_SHORTCUTS)
void fhDebugOverlayDraw(void);
void fhGalleryDrawOverlay(void);
#endif
#if defined(FOXHOLLOW_DEBUG_INPUT_TIMING)
void fhDebugOverlayFrameBegin(void);
void fhDebugOverlayFramePresented(void);
#endif
void fhGalleryUpdate(void);

static VIRetraceCallback sPreRetraceCallback;
static VIRetraceCallback sPostRetraceCallback;
static void* sNextFrameBuffer;
static u32 sRetraceCount;
static int sFrameOpen;
static int sBlack;
static Uint64 sNextRetraceNs;

void fhGXCompleteFrame(void);

enum { VI_RETRACE_DEFAULT_HZ = 60 };

static void wait_for_retrace_deadline(void) {
  const int limit = fhConfigFrameLimit();
  Uint64 periodNs;
  Uint64 now;

  if (limit == 0) {
    sNextRetraceNs = 0;
    return;
  }

  periodNs = (Uint64)fhConfigFramePeriodNs();
  if (periodNs == 0) periodNs = SDL_NS_PER_SECOND / (Uint64)(limit > 0 ? limit : VI_RETRACE_DEFAULT_HZ);
  now = SDL_GetTicksNS();

  if (sNextRetraceNs == 0) {
    sNextRetraceNs = now + periodNs;
  } else if (now >= sNextRetraceNs + periodNs) {
    /* Do not run several retraces back-to-back after a long host stall. */
#if defined(_WIN32)
    /* The frame is already late: go on now. Waiting here made every long hitch one whole frame longer. */
    sNextRetraceNs = now;
#else
    sNextRetraceNs = now + periodNs;
#endif
  }

  const Uint64 deadline = sNextRetraceNs;
  sNextRetraceNs += periodNs;
  if (now + 150000ULL < deadline) {
    struct timespec mono;
    struct timespec wake;
    long long wakeNs;
#ifdef _WIN32
    /* Windows: coarse sleep to ~2 ms before the deadline, the spin below covers the rest. */
    (void)mono; (void)wake; (void)wakeNs;
    if (deadline - now > 2500000ULL) SDL_DelayNS(deadline - now - 2000000ULL);
#else
    clock_gettime(CLOCK_MONOTONIC, &mono);
    wakeNs = (long long)mono.tv_sec * 1000000000LL + mono.tv_nsec + (long long)(deadline - now - 150000ULL);
    wake.tv_sec = (time_t)(wakeNs / 1000000000LL);
    wake.tv_nsec = (long)(wakeNs % 1000000000LL);
    while (clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &wake, NULL) == EINTR) {
    }
#endif
    now = SDL_GetTicksNS();
  }
  while (now < deadline) {
#if defined(__aarch64__)
    __asm__ __volatile__("yield" ::: "memory");
#endif
    now = SDL_GetTicksNS();
  }
}

static void shutdown_and_exit(void) {
#ifndef __ANDROID__
  { extern void fhPcResumeOnClose(void); fhPcResumeOnClose(); }
#endif
#ifdef _WIN32
  { extern void fhPcNote(const char* what, int stack); fhPcNote("closed by the player (window or menu)", 0); }
#endif
  fhAutosaveShutdown();
  fhModsShutdown();
  aurora_dvd_close();
  aurora_shutdown();
  exit(0);
}

static void pump_events(void) {
  const AuroraEvent* event = aurora_update();
  int quitting = fhQuitRequested();

  while (event != NULL && event->type != AURORA_NONE) {
    if (event->type == AURORA_EXIT) {
      quitting = 1;
    }
    ++event;
  }
  if (quitting) {
    shutdown_and_exit();
  }
}

void foxhollowFramePumpInit(void) {
  pump_events();
  sFrameOpen = aurora_begin_frame();
}

#if defined(_WIN32)
extern void fhPcSpikeMark(int k); /* test runs only, see pc/fhpc_spikes.cpp */
#define FH_SPIKE_MARK(k) fhPcSpikeMark(k)
#else
#define FH_SPIKE_MARK(k) ((void)0)
#endif

void VIWaitForRetrace(void) {
  FH_SPIKE_MARK(0);
  if (sFrameOpen) {
    fhModsDraw();
#ifndef __ANDROID__
    { extern void fhPcDraw(void); fhPcDraw(); }
#endif
#if defined(FOXHOLLOW_DEBUG_SHORTCUTS)
    fhDebugOverlayDraw();
    fhGalleryDrawOverlay();
#endif
    if (sBlack) {
      fhDrawBlackScreen();
    }
    fhGXCompleteFrame();
    FH_SPIKE_MARK(1);
    aurora_end_frame();
#if defined(FOXHOLLOW_DEBUG_INPUT_TIMING)
    fhDebugOverlayFramePresented();
#endif
    sFrameOpen = 0;
  }
  FH_SPIKE_MARK(2);
  fhModsUpdate();
  fhGalleryUpdate();
  fhAutosaveUpdate();
  FH_SPIKE_MARK(3);
  wait_for_retrace_deadline();
  FH_SPIKE_MARK(4);
  pump_events();
  FH_SPIKE_MARK(5);
  while (!aurora_begin_frame()) {
    pump_events();
  }
  sFrameOpen = 1;
  FH_SPIKE_MARK(6);
#if defined(FOXHOLLOW_DEBUG_INPUT_TIMING)
  fhDebugOverlayFrameBegin();
#endif
  fhAIPump();

  sRetraceCount++;
  if (sPreRetraceCallback) {
    sPreRetraceCallback(sRetraceCount);
  }
  if (sPostRetraceCallback) {
    sPostRetraceCallback(sRetraceCount);
  }
}

VIRetraceCallback VISetPreRetraceCallback(VIRetraceCallback cb) {
  VIRetraceCallback prev = sPreRetraceCallback;
  sPreRetraceCallback = cb;
  return prev;
}

VIRetraceCallback VISetPostRetraceCallback(VIRetraceCallback cb) {
  VIRetraceCallback prev = sPostRetraceCallback;
  sPostRetraceCallback = cb;
  return prev;
}

void VISetNextFrameBuffer(void* fb) { sNextFrameBuffer = fb; }
void* VIGetNextFrameBuffer(void) { return sNextFrameBuffer; }
void VISetBlack(BOOL black) { sBlack = black ? 1 : 0; }
u32 VIGetRetraceCount(void) { return sRetraceCount; }
u32 VIGetNextField(void) { return 0; }
u32 VIGetDTVStatus(void) { return 1; }

void fhAdpfBoostMapLoad(void) {}

