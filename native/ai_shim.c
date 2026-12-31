#include "foxhollow_config.h"
#include <dolphin/ai.h>
#include <dolphin/dvd.h>
#include <SDL3/SDL.h>
#include <stdio.h>

#include "foxhollow_compat.h"

#define AI_DMA_SAMPLE_RATE 32028
#define AI_STREAM_SAMPLE_RATE 48043
#define AI_STREAM_BLOCK_SIZE 32
#define AI_STREAM_BLOCK_FRAMES 28
#define AI_OUTPUT_QUEUE_MS 72
#define AI_DMA_QUEUE_BYTES ((AI_DMA_SAMPLE_RATE * 4 * AI_OUTPUT_QUEUE_MS) / 1000)
#define AI_STREAM_QUEUE_BYTES ((AI_STREAM_SAMPLE_RATE * 4 * AI_OUTPUT_QUEUE_MS) / 1000)

static AIDCallback sDmaCallback;
static AISCallback sStreamCallback;
static uintptr_t sDmaStartAddr;
static u32 sDmaLength;
static u32 sDspSampleRate;
static u32 sStreamPlayState;
static u32 sStreamVolLeft;
static u32 sStreamVolRight;
static u32 sDmaRunning;
static u32 sStreamSampleCount;
static u32 sStreamTrigger;
#if defined(FOXHOLLOW_DEBUG_SHORTCUTS)
static u32 sMuted = 0;
static u32 sMuteKeyWasDown;
#endif
static SDL_AudioDeviceID sAudioDevice;
static u32 sStreamSampleRate = AI_SAMPLERATE_48KHZ;
static SDL_AudioStream* sOutputStream;
static SDL_AudioStream* sStreamOutput;
static SDL_AudioDeviceID aiEnsureDevice(void) { if (sAudioDevice != 0) return sAudioDevice; 
#ifdef __ANDROID__
SDL_SetHint("SDL_AUDIO_DRIVER", "aaudio"); SDL_SetHint("SDL_AUDIO_DEVICE_SAMPLE_FRAMES", "512");
#endif
 if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) { fprintf(stderr, "[foxhollow] SDL audio init failed: %s\n", SDL_GetError()); return 0; } SDL_AudioSpec devSpec; SDL_zero(devSpec); devSpec.format = SDL_AUDIO_S16; devSpec.channels = 2; devSpec.freq = 48000; sAudioDevice = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &devSpec); if (sAudioDevice != 0) SDL_ResumeAudioDevice(sAudioDevice); return sAudioDevice; }
static float sUserMasterGain = 1.0f;
static float sUserVoiceGain = 1.0f;
#if defined(FOXHOLLOW_DEBUG_SHORTCUTS)
#define AI_MUTE_GAIN (sMuted != 0 ? 0.0f : 1.0f)
#else
#define AI_MUTE_GAIN 1.0f
#endif
static void aiApplyGains(void) {
  if (sOutputStream != NULL) SDL_SetAudioStreamGain(sOutputStream, AI_MUTE_GAIN * sUserMasterGain);
  if (sStreamOutput != NULL) SDL_SetAudioStreamGain(sStreamOutput, AI_MUTE_GAIN * sUserMasterGain * sUserVoiceGain);
}

extern void fhSynthSetUserGains(float music, float fx);
int gFhSfxUserPct[FH_SFX_USER_COUNT] = {100, 100, 100, 100, 100};
int gFhSfxUserGen = 0;
/* Volumes from the AUDIO tab, in percent. Master and voices are plain sample gains, so they are squared to sound
 * even; the synth's own volume table already does that for music and effects. */
void fhAudioSetUserVolumes(int master, int music, int voices, int effects, const int* sfxPct) {
  int i;
  sUserMasterGain = (master / 100.0f) * (master / 100.0f);
  sUserVoiceGain = (voices / 100.0f) * (voices / 100.0f);
  fhSynthSetUserGains(music / 100.0f, effects / 100.0f);
  for (i = 0; i < FH_SFX_USER_COUNT; i++) gFhSfxUserPct[i] = sfxPct[i];
  gFhSfxUserGen++;
  aiApplyGains();
}
static u8* sStreamData;
static u32 sStreamDataLength;
static u32 sStreamDataOffset;
static s32 sStreamHistLeft1;
static s32 sStreamHistLeft2;
static s32 sStreamHistRight1;
static s32 sStreamHistRight2;

#if defined(FOXHOLLOW_DEBUG_SHORTCUTS)
static void aiSetMuted(u32 muted) {
  sMuted = muted;
  aiApplyGains();
  fprintf(stderr, "[foxhollow] audio %s\n", muted != 0 ? "muted" : "unmuted");
}

static void aiUpdateMuteToggle(void) {
  int keyCount;
  const bool* keys = SDL_GetKeyboardState(&keyCount);
  u32 muteKeyDown = keyCount > SDL_SCANCODE_M && keys[SDL_SCANCODE_M];

  { static int sLastMute = 0; int mNow = fhConfigAudioMuted(); if (mNow != sLastMute) { sLastMute = mNow; sMuted = mNow; } }
  if (muteKeyDown != 0 && sMuteKeyWasDown == 0 && !fhKeyboardCaptured()) {
    aiSetMuted(sMuted == 0);
  }
  sMuteKeyWasDown = muteKeyDown;
}
#endif

static void aiOpenOutput(void) { SDL_AudioSpec inSpec, devSpec; SDL_AudioDeviceID dev; if (sOutputStream != NULL) return; dev = aiEnsureDevice(); if (dev == 0) return; SDL_zero(inSpec); inSpec.format = SDL_AUDIO_S16; inSpec.channels = 2; inSpec.freq = AI_DMA_SAMPLE_RATE; SDL_zero(devSpec); devSpec.format = SDL_AUDIO_S16; devSpec.channels = 2; devSpec.freq = 48000; sOutputStream = SDL_CreateAudioStream(&inSpec, &devSpec); if (sOutputStream != NULL) SDL_BindAudioStream(dev, sOutputStream); aiApplyGains(); }

static void aiOpenStreamOutput(void) { SDL_AudioSpec inSpec, devSpec; SDL_AudioDeviceID dev; if (sStreamOutput != NULL) return; dev = aiEnsureDevice(); if (dev == 0) return; SDL_zero(inSpec); inSpec.format = SDL_AUDIO_S16; inSpec.channels = 2; inSpec.freq = (sStreamSampleRate == AI_SAMPLERATE_32KHZ) ? AI_DMA_SAMPLE_RATE : AI_STREAM_SAMPLE_RATE; SDL_zero(devSpec); devSpec.format = SDL_AUDIO_S16; devSpec.channels = 2; devSpec.freq = 48000; sStreamOutput = SDL_CreateAudioStream(&inSpec, &devSpec); if (sStreamOutput != NULL) SDL_BindAudioStream(dev, sStreamOutput); aiApplyGains(); }

static s16 aiDecodeStreamSample(s32 bits, s32 predictorScale, s32* hist1, s32* hist2) {
  s32 hist;
  s32 sample;

  switch (predictorScale >> 4) {
  case 1:
    hist = *hist1 * 0x3c;
    break;
  case 2:
    hist = (*hist1 * 0x73) - (*hist2 * 0x34);
    break;
  case 3:
    hist = (*hist1 * 0x62) - (*hist2 * 0x37);
    break;
  default:
    hist = 0;
    break;
  }
  hist = SDL_clamp((hist + 0x20) >> 6, -0x200000, 0x1fffff);
  sample = SDL_clamp((((s16)(bits << 12) >> (predictorScale & 0xf)) << 6) + hist, -0x200000, 0x1fffff);
  *hist2 = *hist1;
  *hist1 = sample;
  return (s16)SDL_clamp(sample >> 6, -0x8000, 0x7fff);
}

static void aiPumpStream(void) {
  int queued;

  if (sStreamPlayState != AI_STREAM_START || sStreamData == NULL) {
    return;
  }

  queued = sStreamOutput != NULL ? SDL_GetAudioStreamQueued(sStreamOutput) : 0;
  while (sStreamOutput != NULL && queued < AI_STREAM_QUEUE_BYTES &&
         sStreamDataOffset + AI_STREAM_BLOCK_SIZE <= sStreamDataLength) {
    const u8* block = sStreamData + sStreamDataOffset;
    s16 pcm[AI_STREAM_BLOCK_FRAMES * 2];
    int i;

    for (i = 0; i < AI_STREAM_BLOCK_FRAMES; i++) {
      const u8 sample = block[i + 4];
      s32 left = aiDecodeStreamSample(sample & 0xf, block[0], &sStreamHistLeft1, &sStreamHistLeft2);
      s32 right = aiDecodeStreamSample(sample >> 4, block[1], &sStreamHistRight1, &sStreamHistRight2);
      pcm[i * 2] = (s16)((left * (s32)sStreamVolLeft) / 255);
      pcm[i * 2 + 1] = (s16)((right * (s32)sStreamVolRight) / 255);
    }
    if (sStreamOutput != NULL) {
      SDL_PutAudioStreamData(sStreamOutput, pcm, sizeof(pcm));
      queued += sizeof(pcm);
    }
    sStreamDataOffset += AI_STREAM_BLOCK_SIZE;
    sStreamSampleCount += AI_STREAM_BLOCK_FRAMES;
    if (sStreamCallback != NULL && sStreamTrigger != 0 && sStreamSampleCount >= sStreamTrigger) {
      sStreamCallback(sStreamSampleCount);
    }
  }

  if (sStreamDataOffset + AI_STREAM_BLOCK_SIZE > sStreamDataLength) {
    sStreamPlayState = AI_STREAM_STOP;
  }
}

void AIInit(u8* stack) { (void)stack; }
void AIReset(void) { AIStopDMA(); }

static int sStreamSerial;
/* How much of the running voice stream has really been played, in 60ths of a second. Returns a number that is different
 * for every stream, 0 when none is playing. */
int fhAIVoiceClock(float* ticks) {
  int left;
  if (sStreamPlayState != AI_STREAM_START || sStreamData == NULL || sStreamOutput == NULL) return 0;
  left = (int)(sStreamDataOffset / AI_STREAM_BLOCK_SIZE) * AI_STREAM_BLOCK_FRAMES - SDL_GetAudioStreamQueued(sStreamOutput) / 4;
  *ticks = left > 0 ? (float)left * 60.0f / (float)AI_STREAM_SAMPLE_RATE : 0.0f;
  return sStreamSerial;
}

int fhAIPrepareStream(void* fileInfoPtr) {
  DVDFileInfo* fileInfo = fileInfoPtr;
  u8* data;
  s32 bytesRead;

  if (fileInfo == NULL || fileInfo->length == 0 || (fileInfo->length & (AI_STREAM_BLOCK_SIZE - 1)) != 0) {
    return 0;
  }
  data = SDL_aligned_alloc(32, fileInfo->length);
  if (data == NULL) {
    fprintf(stderr, "[foxhollow] Unable to allocate %u bytes for stream audio\n", fileInfo->length);
    return 0;
  }
  bytesRead = DVDReadPrio(fileInfo, data, (s32)fileInfo->length, 0, 2);
  if (bytesRead != (s32)fileInfo->length) {
    fprintf(stderr, "[foxhollow] Unable to read stream audio (%d/%u bytes)\n", bytesRead,
            fileInfo->length);
    SDL_aligned_free(data);
    return 0;
  }

  if (sStreamData != NULL) {
    SDL_aligned_free(sStreamData);
  }
  sStreamData = data;
  sStreamDataLength = fileInfo->length;
  sStreamDataOffset = 0;
  if (++sStreamSerial <= 0) sStreamSerial = 1;
  sStreamSampleCount = 0;
  sStreamHistLeft1 = 0;
  sStreamHistLeft2 = 0;
  sStreamHistRight1 = 0;
  sStreamHistRight2 = 0;
  sStreamPlayState = AI_STREAM_STOP;
  aiOpenStreamOutput();
  if (sStreamOutput != NULL) {
    if (sAudioDevice != 0) SDL_ResumeAudioDevice(sAudioDevice);
    SDL_ClearAudioStream(sStreamOutput);
  }
  return 1;
}

AIDCallback AIRegisterDMACallback(AIDCallback callback) {
  AIDCallback previous = sDmaCallback;
  sDmaCallback = callback;
  return previous;
}

void AIInitDMA(uintptr_t startAddr, u32 length) {
  sDmaStartAddr = startAddr;
  sDmaLength = length;
}

void AIStartDMA(void) {
  aiOpenOutput();
  sDmaRunning = 1;
  if (sOutputStream != NULL) {
    SDL_ResumeAudioStreamDevice(sOutputStream);
  }
}

void AIStopDMA(void) {
  sDmaRunning = 0;
  if (sOutputStream != NULL) {
    if (sAudioDevice != 0) SDL_ResumeAudioDevice(sAudioDevice);
    SDL_ClearAudioStream(sOutputStream);
  }
}

void fhAIPump(void) {
  int dmaQueued = sOutputStream != NULL ? SDL_GetAudioStreamQueued(sOutputStream) : 0;

#if defined(FOXHOLLOW_DEBUG_SHORTCUTS)
  aiUpdateMuteToggle();
#endif
  aiPumpStream();
  int fhGuard = 64;
  while (sDmaRunning != 0 && sOutputStream != NULL && dmaQueued < AI_DMA_QUEUE_BYTES) {
    AIDCallback callback;

    if (--fhGuard < 0) {
      break;
    }
    if (sOutputStream != NULL && sDmaStartAddr != 0 && sDmaLength != 0) {
      SDL_PutAudioStreamData(sOutputStream, (const void*)sDmaStartAddr, (int)sDmaLength);
      dmaQueued += sDmaLength;
    } else if (sDmaCallback == NULL) {
      break;
    }
    callback = sDmaCallback;
    if (callback != NULL) {
      callback();
    }
  }
}

uintptr_t fhAIGetDMAStartAddr(void) { return sDmaStartAddr; }
u32 AIGetDMAStartAddr(void) { return (u32)sDmaStartAddr; }
u32 AIGetDMALength(void) { return sDmaLength; }
AIDCallback AIGetDMACallback(void) { return sDmaCallback; }
BOOL AIGetDMAEnableFlag(void) { return sDmaRunning != 0; }
u32 AIGetDMABytesLeft(void) { return sDmaLength; }
BOOL AICheckInit(void) { return TRUE; }
void AISetDSPSampleRate(u32 rate) { sDspSampleRate = rate; }
u32 AIGetDSPSampleRate(void) { return sDspSampleRate; }
AISCallback AIRegisterStreamCallback(AISCallback callback) {
  AISCallback previous = sStreamCallback;
  sStreamCallback = callback;
  return previous;
}
u32 AIGetStreamSampleCount(void) { return sStreamSampleCount; }
void AIResetStreamSampleCount(void) { sStreamSampleCount = 0; }
void AISetStreamTrigger(u32 trigger) { sStreamTrigger = trigger; }
u32 AIGetStreamTrigger(void) { return sStreamTrigger; }
void AISetStreamPlayState(u32 state) {
  sStreamPlayState = state;
  if (sStreamOutput == NULL) {
    return;
  }
  if (state == AI_STREAM_START) {
    SDL_ResumeAudioStreamDevice(sStreamOutput);
  } else {
    if (sAudioDevice != 0) SDL_ResumeAudioDevice(sAudioDevice);
    SDL_ClearAudioStream(sStreamOutput);
  }
}
u32 AIGetStreamPlayState(void) { return sStreamPlayState; }
void AISetStreamSampleRate(u32 rate) { sStreamSampleRate = rate; if (sStreamOutput != NULL) { SDL_AudioSpec inSpec, devSpec; SDL_zero(inSpec); inSpec.format = SDL_AUDIO_S16; inSpec.channels = 2; inSpec.freq = (rate == AI_SAMPLERATE_32KHZ) ? AI_DMA_SAMPLE_RATE : AI_STREAM_SAMPLE_RATE; SDL_zero(devSpec); devSpec.format = SDL_AUDIO_S16; devSpec.channels = 2; devSpec.freq = 48000; SDL_SetAudioStreamFormat(sStreamOutput, &inSpec, &devSpec); } }
u32 AIGetStreamSampleRate(void) { return sStreamSampleRate; }
void AISetStreamVolLeft(u8 vol) { sStreamVolLeft = vol; }
void AISetStreamVolRight(u8 vol) { sStreamVolRight = vol; }
u8 AIGetStreamVolLeft(void) { return (u8)sStreamVolLeft; }
u8 AIGetStreamVolRight(void) { return (u8)sStreamVolRight; }
