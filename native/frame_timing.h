#ifndef MAIN_FRAME_TIMING_H_
#define MAIN_FRAME_TIMING_H_

#include "types.h"

/*
 * Per-frame timing globals (set by the main-loop / platform interface in
 * pi_dolphin). timeDelta is the elapsed time for this frame, used to
 * integrate motion; oneOverTimeDelta is its reciprocal; framesThisStep is
 * the number of game frames advanced.
 */
extern f32 timeDelta;
extern f32 oneOverTimeDelta;
extern u8 framesThisStep;
extern u8 framesThisStepUnclamped;
extern u8 gFhTickStep;
extern u8 gFhHighRate;
/*
 * Frame-rate independence (see also the rules in the port notes).
 * The game logic clock is 60 ticks a second. At 60 fps every frame is one tick
 * (timeDelta ~ 1.0, gFhTickStep == 1, gFhHighRate == 0) and every macro below
 * reduces to the original expression. Above 60 (gFhHighRate == 1) each drawn
 * frame is a fraction of a tick: timeDelta = 60/fps (0.5 at 120, 0.25 at 240,
 * ~0.42 at 143), gFhTickStep is 1 on the one frame per tick where the tick
 * lands and 0 on the others, and gFhPhase0/gFhPhase1 are the position inside
 * the current tick before and after this frame (gFhPhase1 - gFhPhase0 == timeDelta).
 */
extern f32 gFhPhase0;
extern f32 gFhPhase1;
int fhIStepPhase(f32 perTick);
f32 fhPowDt(f32 k);
/* float state, continuous: x += c * FH_FRAME_SCALE() */
#define FH_FRAME_SCALE() (gFhHighRate ? timeDelta : 1.0f)
/* true on the one frame per tick: gate discrete things (random chances, one-shot spawns, sounds) */
#define FH_TICK() (gFhTickStep != 0)
/* whole-number state advanced by a float amount: applies a full tick's worth on tick frames */
#define FH_TICK_TIME_DELTA() (gFhHighRate ? (f32)gFhTickStep : timeDelta)
#define FH_INT_TIME_DELTA() (gFhHighRate ? (int)gFhTickStep : (int)timeDelta)
/* multiplicative decay applied once per tick (logic) */
#define FH_DAMP(k) (gFhTickStep != 0 ? (k) : 1.0f)
/* multiplicative decay spread smoothly over the drawn frames (visible motion): x *= FH_DAMP_SMOOTH(0.97f) */
#define FH_DAMP_SMOOTH(k) (gFhHighRate ? fhPowDt(k) : (k))
/* approach factor spread smoothly: x += (target - x) * FH_LERP_K(0.1f) */
#define FH_LERP_K(k) (gFhHighRate ? 1.0f - fhPowDt(1.0f - (k)) : (k))
/* whole-number step of n per tick, spread evenly over the drawn frames, exact at any rate: rot += FH_ISTEP(0x100) */
#define FH_ISTEP(n) (gFhHighRate ? fhIStepPhase((f32)(n)) : (int)(n))
/* same, for "rate * timeDelta" added to whole-number state: x += FH_ISTEPF(rate) replaces x += rate * timeDelta */
#define FH_ISTEPF(rate) (gFhHighRate ? (f32)fhIStepPhase((f32)(rate)) : (f32)(rate) * timeDelta)
/* same, for an amount v that already holds this frame's share (contains timeDelta): x += FH_ISTEP_FRAC(v) replaces x += v */
#define FH_ISTEP_FRAC(v) (gFhHighRate ? (f32)fhIStepPhase((v) * oneOverTimeDelta) : (v))
/* same, for a per-tick float amount v without any time factor: x += FH_ISTEPV(v) replaces x += v (x whole-number) */
#define FH_ISTEPV(v) (gFhHighRate ? (f32)fhIStepPhase((f32)(v)) : (v))
/* 1 / FH_FRAME_SCALE(): turns an amount moved this frame into a per-tick amount */
#define FH_INV_SCALE() (gFhHighRate ? oneOverTimeDelta : 1.0f)
/* end test for a blend that runs scale -= decay * timeDelta down to 0. At 60 the last whole step lands on the frame it
 * is taken; above 60 it would land almost a tick later, and commands on that tick would be missed. So above 60 it ends
 * on the tick frame that takes the last step. */
#define FH_BLEND_DONE(scale, decay) ((scale) <= 0.0f || (gFhHighRate && FH_TICK() && (scale) <= 1.001f * (decay)))

/*
 * Emit filter for spawn functions (particles, sounds). At 60 one drawn frame is one tick, so a call site that
 * emits every frame emits once per tick. Above 60 the same site runs on several frames of a tick: the first of
 * those frames may emit (any number of times), the later ones are filtered. One-shots are therefore never lost
 * and steady emitters keep their 60 Hz rate. Always 0 at 60.
 */
extern u32 gFhTickNo;
extern u32 gFhFrameNo;
int fhEmitRepeat(const void* caller, const void* obj, int id);
#define FH_EMIT_REPEAT(obj, id) (gFhHighRate && fhEmitRepeat(__builtin_return_address(0), (obj), (id)))

void setFrameCountdown(s8 count);

#endif
