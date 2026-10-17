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

#include "RumbleCollisions.h"
#include "RumbleCore.h"
#include "RumbleGame.h"

// One sampled tick: the time, the core's snapshot (state, |velocity| speed, pedals, ...) and the raw car it came
// from, for raw fields the snapshot doesn't carry (signed speed, raw gear, pending shift, surface ids).
struct RumbleDetectorInput {
  double            time;  // s, steady clock
  RumbleCarSnapshot snapshot;
  RumbleUG2Car      car;
  RumbleCollisionFrame collisions;  // the contacts on the player's car since the last tick (ticket 13)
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

// --- Collisions (ticket 13): impacts and scrapes from the game's collision events ---
// The contacts come from the hook on CollisionEvent::Accumulate (RumbleCollisions.h). A hit is an impact scaled by
// the game's own impact input, a sliding contact is a scrape. The speed-drop rule above stays as the fallback: it
// decides only when no contact came near the tick (the hook isn't installed, or it missed the hit). Research and
// deviations from the game's rumble: docs/research/collision-events.md.

const float  RUMBLE_COLLISION_MIN_INPUT       = 2.0f;   // the game's Impact range: inputs below 2 don't rumble
const float  RUMBLE_COLLISION_FULL_INPUT      = 11.0f;  // and 11 is its strongest
const double RUMBLE_COLLISION_FALLBACK_WINDOW = 0.1;    // s: a contact this recent owns the tick's speed drop

struct RumbleCollisionState {
  bool   hasContact  = false;
  double contactTime = 0.0;
  bool   hasImpact   = false;
  double impactTime  = 0.0;
};

// Runs the speed-drop rule (its state lives in `drop`) and the collision events together and writes out.impact and
// out.scrapeSpeed.
inline void RumbleDetectCollisions(RumbleCollisionState& s, RumbleImpactState& drop, const RumbleDetectorInput& in,
                                   RumbleEvents& out) {
  RumbleEvents fallback = {};
  RumbleDetectImpact(drop, in, fallback);
  if (in.snapshot.state != kRumbleDriving) return;

  const RumbleCollisionFrame& c     = in.collisions;
  bool                        fresh = c.contacts > 0 && in.time - c.time <= RUMBLE_DETECTOR_MAX_GAP;
  if (fresh) {
    s.hasContact  = true;
    s.contactTime = in.time;
  }
  bool contactNear = s.hasContact && in.time - s.contactTime <= RUMBLE_COLLISION_FALLBACK_WINDOW && in.time >= s.contactTime;

  float impact = 0.0f;
  if (fresh) {
    bool hits = c.hitKind == kRumbleHitWall || c.hitKind == kRumbleHitCar || c.hitKind == kRumbleHitObject;
    if (hits && c.hitInput >= RUMBLE_COLLISION_MIN_INPUT) {
      float t = (c.hitInput - RUMBLE_COLLISION_MIN_INPUT) / (RUMBLE_COLLISION_FULL_INPUT - RUMBLE_COLLISION_MIN_INPUT);
      impact  = RumbleClamp01(RUMBLE_IMPACT_MIN_HIT + (1.0f - RUMBLE_IMPACT_MIN_HIT) * t);
    }
    if (c.slideSpeed > out.scrapeSpeed) out.scrapeSpeed = c.slideSpeed;
  } else if (!contactNear) {
    impact = fallback.impact;
  }

  bool due = !s.hasImpact || in.time - s.impactTime >= RUMBLE_IMPACT_MIN_GAP || in.time < s.impactTime;
  if (impact > 0.0f && due) {
    if (impact > out.impact) out.impact = impact;
    s.hasImpact  = true;
    s.impactTime = in.time;
  }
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

// --- NOS (ticket 09): the engage edge ---
// The snapshot's nosEngaged is the nitrous start tick being set (docs/research/nos.md). Only a live tick that sees it
// go from off to on is an engage: NOS already burning on the first tick after a reset (a pause, a skipped tick) is
// held, not engaged, so it gets the core's sustain without a kick. A state edge, so no RUMBLE_DETECTOR_MAX_GAP rule.

struct RumbleNosState {
  bool hasPrevious = false;
  bool wasEngaged  = false;
};

inline void RumbleDetectNos(RumbleNosState& s, const RumbleDetectorInput& in, RumbleEvents& out) {
  bool engaged = in.snapshot.nosEngaged;
  bool live    = in.snapshot.state == kRumbleDriving;
  if (live && s.hasPrevious && engaged && !s.wasEngaged) out.nosEngage = true;
  s.hasPrevious = live;
  s.wasEngaged  = engaged;
}

// --- all detectors ---

struct RumbleDetectorState {
  RumbleImpactState impact;
  RumbleCollisionState collisions;
  RumbleGearState   gear;
  RumbleNosState    nos;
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
  RumbleDetectCollisions(s.collisions, s.impact, in, events);  // runs RumbleDetectImpact as its fallback
  RumbleDetectGearShift(s.gear, in, events);
  RumbleDetectNos(s.nos, in, events);
  return events;
}
