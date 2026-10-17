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

// --- all detectors ---

struct RumbleDetectorState {
  RumbleImpactState impact;
  RumbleCollisionState collisions;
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
  return events;
}
