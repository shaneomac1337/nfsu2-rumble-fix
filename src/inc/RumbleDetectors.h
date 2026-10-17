/*
// clang-format off
//
//    MIT License
//    Rumble: Copyright (c) 2026 Martin Penkava
//
// clang-format on
*/

// The UG2 event detectors: turn the sequence of car snapshots into the core's detected events. Pure: no Windows
// headers and no game memory, so the host tests drive them from scripted snapshots.
//
// Layout: one detector per section, each a state struct (members default-initialised) plus one RumbleDetect<Name> function that reads the tick's
// RumbleDetectorInput and writes its fields of RumbleEvents. RumbleDetectorState holds every detector's state and
// RumbleDetectEvents runs them all in order. To add a detector: add its section (state + function) below the last
// one, one member to RumbleDetectorState and one call to RumbleDetectEvents.
//
// Detectors only see live ticks. Outside Driving and Countdown, and whenever the game layer skips a tick, every
// detector's state is reset, so nothing compares across a pause, a replay, the front end or a reader fault.

#pragma once

#include "RumbleCore.h"
#include "RumbleGame.h"

// One sampled tick: the time, the core's snapshot (state, |velocity| speed, pedals, ...) and the raw car it came
// from, for raw fields the snapshot doesn't carry (signed speed, raw gear, pending shift, surface ids).
struct RumbleDetectorInput {
  double            time;  // s, steady clock
  RumbleCarSnapshot snapshot;
  RumbleUG2Car      car;
};

// A tick that comes later than this after the previous one (a hitch, a load) is not compared with it.
const double RUMBLE_DETECTOR_MAX_GAP = 0.25;

// --- Impacts (ticket 06): the speed-drop rule ---
// The game's own FF jolts on the same rule (docs/research/car-snapshot.md). Ticket 13 refines or replaces it with
// collision-event data.

const float  RUMBLE_IMPACT_MIN_DROP  = 4.0f;   // m/s lost in one tick
const double RUMBLE_IMPACT_MIN_GAP   = 0.15;   // s from one impact to the next
const float  RUMBLE_IMPACT_FULL_DROP = 16.0f;  // m/s lost for a full-strength impact
const float  RUMBLE_IMPACT_MIN_HIT   = 0.25f;  // strength of a drop just over the threshold

struct RumbleImpactState {
  bool   hasPrevious   = false;
  float  previousSpeed = 0.0f;
  double previousTime  = 0.0;
  bool   hasImpact     = false;
  double impactTime    = 0.0;
};

// Strength grows linearly with the drop, from a light hit just over the threshold (the core plays the light motor
// only) to full at RUMBLE_IMPACT_FULL_DROP; the core then applies the Impacts setting.
inline void RumbleDetectImpact(RumbleImpactState& s, const RumbleDetectorInput& in, RumbleEvents& out) {
  float speed = in.snapshot.speed;
  bool  live  = in.snapshot.state == kRumbleDriving;
  if (live && s.hasPrevious && in.time - s.previousTime <= RUMBLE_DETECTOR_MAX_GAP) {
    float drop = s.previousSpeed - speed;
    bool  due  = !s.hasImpact || in.time - s.impactTime >= RUMBLE_IMPACT_MIN_GAP || in.time < s.impactTime;
    if (drop > RUMBLE_IMPACT_MIN_DROP && due) {
      float t    = (drop - RUMBLE_IMPACT_MIN_DROP) / (RUMBLE_IMPACT_FULL_DROP - RUMBLE_IMPACT_MIN_DROP);
      out.impact = RumbleClamp01(RUMBLE_IMPACT_MIN_HIT + (1.0f - RUMBLE_IMPACT_MIN_HIT) * t);
      s.hasImpact  = true;
      s.impactTime = in.time;
    }
  }
  s.hasPrevious   = live;
  s.previousSpeed = speed;
  s.previousTime  = in.time;
}

// --- Gear shifts (ticket 08): the gear field changing ---
// Works on the raw gear (car+0x434: 0 R, 1 N, 2 first ... 8 seventh, see docs/research/car-snapshot.md). Any change
// between two valid gears is a shift, up or down, including into and out of neutral and reverse. A value outside the
// HUD table (the -1 entry, garbage) is not a gear: it neither knocks nor becomes the gear compared against. Countdown
// ticks are tracked too, so a gear picked on the grid does not knock on the first driving tick; the core ignores the
// knock itself in the countdown.

const int RUMBLE_GEAR_RAW_MIN = 0;  // reverse
const int RUMBLE_GEAR_RAW_MAX = 8;  // seventh

struct RumbleGearState {
  bool   hasPrevious  = false;
  int    previousGear = 0;
  double previousTime = 0.0;
};

inline void RumbleDetectGearShift(RumbleGearState& s, const RumbleDetectorInput& in, RumbleEvents& out) {
  int gear = in.car.gear;
  if (gear < RUMBLE_GEAR_RAW_MIN || gear > RUMBLE_GEAR_RAW_MAX) return;
  bool recent = s.hasPrevious && in.time - s.previousTime <= RUMBLE_DETECTOR_MAX_GAP && in.time >= s.previousTime;
  if (recent && gear != s.previousGear) out.gearShift = true;
  s.hasPrevious  = true;
  s.previousGear = gear;
  s.previousTime = in.time;
}

// --- Drag shift timing (ticket 12): the game's own Perfect Shift / Missed Shift ---
// docs/research/drag-shift-timing.md. The drag HUD (DragTachometer 0x4C7090) rates an upshift on the tick the gear
// changes, from the shift bonus the drivetrain stored when the shift was asked for: above 0.5 is "Perfect Shift!".
// "Missed Shift!" is the gear grind, a shift the gearbox refused (IsGrindingGears), shown on its rising edge.
// Good Shift, Short Shift and Over Rev stay silent: the cue is for Perfect and Missed only. Only in drag races (the
// HUD's flags; the bonus is only written there).

const float RUMBLE_SHIFT_PERFECT_BONUS = 0.5f;  // the HUD's Perfect / Good split

struct RumbleShiftTimingState {
  bool   hasPrevious   = false;
  int    previousGear  = 0;
  bool   previousGrind = false;
  double previousTime  = 0.0;
};

inline void RumbleDetectShiftTiming(RumbleShiftTimingState& s, const RumbleDetectorInput& in, RumbleEvents& out) {
  if (in.car.gear < RUMBLE_GEAR_RAW_MIN || in.car.gear > RUMBLE_GEAR_RAW_MAX) return;  // not a gear (ticket 08)
  bool recent = s.hasPrevious && in.time - s.previousTime <= RUMBLE_DETECTOR_MAX_GAP && in.time >= s.previousTime &&
                in.car.dragRace;
  if (recent && in.car.gear > s.previousGear && in.car.shiftBonus > RUMBLE_SHIFT_PERFECT_BONUS)
    out.shiftCue = kShiftCuePerfect;
  if (recent && in.car.gearGrind && !s.previousGrind) out.shiftCue = kShiftCueMiss;
  s.hasPrevious   = true;
  s.previousGear  = in.car.gear;
  s.previousGrind = in.car.gearGrind;
  s.previousTime  = in.time;
}

// --- all detectors ---

struct RumbleDetectorState {
  RumbleImpactState      impact;
  RumbleGearState        gear;
  RumbleShiftTimingState shiftTiming;
};

// forget every previous tick: the game layer calls it when it skips a tick (the reader faulted)
inline void RumbleResetDetectors(RumbleDetectorState& s) { s = RumbleDetectorState(); }

inline RumbleEvents RumbleDetectEvents(RumbleDetectorState& s, const RumbleDetectorInput& in) {
  RumbleEvents events = {};
  RumbleGameState state = in.snapshot.state;
  if (state != kRumbleDriving && state != kRumbleCountdown) {
    RumbleResetDetectors(s);
    return events;
  }
  RumbleDetectImpact(s.impact, in, events);
  RumbleDetectGearShift(s.gear, in, events);
  RumbleDetectShiftTiming(s.shiftTiming, in, events);
  return events;
}
