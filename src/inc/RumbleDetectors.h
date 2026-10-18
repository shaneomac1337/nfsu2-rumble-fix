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
// UG2 addresses and names (0x406460, DragTachometer 0x4C7090, ...): troikoss/nfsu2-re @ 1087484 (MIT),
// https://github.com/troikoss/nfsu2-re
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
  bool  live  = RumbleIsLive(in.snapshot.state);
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
  if (!RumbleIsLive(in.snapshot.state)) return;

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

// --- Bumps and landings (ticket 07): wheel-load spikes ---
// The loads are the snapshot's: each tyre's share of the car's weight (RumbleMapLoads, ticket 15), so the sum is 1 at
// rest on flat ground and 0 in the air. A bump is a rise against a slow running level of the sum, measured relative to
// that level, so downforce (the sum grows to ~1.7-1.9 at 20-60 m/s) doesn't lower the bar: the road's own ripples
// reach ~1.6x the level, a bump has to double it. A landing needs the car to have been in the air (two or more wheels
// off the ground within the last RUMBLE_LANDING_WINDOW) and a rise of RUMBLE_LANDING_SPIKE car weights over the load
// it had there; its strength is the larger of that rise and the time in the air. Without air even the drive's one-tick
// spikes of ~14 car weights over dips are bumps. Evidence: the drive of 2026-10-18 (docs/research/car-snapshot.md §4).
// The game's own FF load jolt (0x406460, the floats at car+0x370) never fires: nothing in the mover writes that field.
// Its jolt gap (0.15 s) and divisor (4) are kept for the full-strength landing. The GC counterpart is Shock Bottom.

const float  RUMBLE_BUMP_MIN_RISE   = 1.0f;   // x the running level: a bump doubles the load the car is running on
const float  RUMBLE_BUMP_FULL_RISE  = 4.0f;   // x the running level for a full-strength bump
const float  RUMBLE_LOAD_MIN_LEVEL  = 0.5f;   // car weights: the least level a rise is measured against
const float  RUMBLE_LOAD_FULL_SPIKE = 4.0f;   // car weights over the load in the air for a full-strength landing
const float  RUMBLE_LANDING_SPIKE   = 1.5f;   // car weights over the load in the air for a landing
const double RUMBLE_LANDING_WINDOW  = 0.3;    // s from the last tick in the air within which a spike is a landing
const int    RUMBLE_AIR_WHEELS      = 2;      // wheels off the ground for the car to be in the air
const float  RUMBLE_LANDING_FULL_AIR = 1.0f;  // s in the air for a full-strength landing
const double RUMBLE_LOAD_MIN_GAP    = 0.15;   // s between two load hits, as the game's jolt
const float  RUMBLE_LOAD_LEVEL_TIME = 1.0f;   // s, time constant of the running level

struct RumbleLoadState {
  bool   hasLevel = false;
  float  level    = 0.0f;
  double time     = 0.0;
  bool   armed    = true;  // the spike has fallen back since the last hit
  bool   hasHit   = false;
  double hitTime  = 0.0;
  bool   hasAir   = false;  // a tick in the air: at least RUMBLE_AIR_WHEELS wheels off the ground
  double airStart = 0.0;    // the first tick of this spell in the air
  double airTime  = 0.0;    // the last tick in the air
  float  airLoad  = 0.0f;   // the least summed load in the air within the landing window
  bool   landed   = false;  // this spell in the air has landed; the next starts once the car is back on the ground
};

inline void RumbleTrackAir(RumbleLoadState& s, const RumbleDetectorInput& in, float sum) {
  int off = 0;
  for (int i = 0; i < 4; i++) off += in.snapshot.onGround[i] ? 0 : 1;
  if (off < RUMBLE_AIR_WHEELS) s.landed = false;
  if (off < RUMBLE_AIR_WHEELS || s.landed) return;
  bool recent = s.hasAir && in.time - s.airTime <= RUMBLE_LANDING_WINDOW && in.time >= s.airTime;
  s.airLoad   = recent && s.airLoad < sum ? s.airLoad : sum;
  if (!recent) s.airStart = in.time;
  s.hasAir    = true;
  s.airTime   = in.time;
}

inline void RumbleDetectLoadSpike(RumbleLoadState& s, const RumbleDetectorInput& in, RumbleEvents& out) {
  float sum = 0.0f;
  for (int i = 0; i < 4; i++) sum += in.snapshot.load[i];
  bool live = RumbleIsLive(in.snapshot.state);
  if (!live || !s.hasLevel || in.time - s.time > RUMBLE_DETECTOR_MAX_GAP || in.time < s.time) {
    s.hasLevel = live;
    s.level    = sum;
    s.time     = in.time;
    s.armed    = true;
    s.hasAir   = false;
    s.landed   = false;
    RumbleTrackAir(s, in, sum);
    return;
  }
  float level = s.level > RUMBLE_LOAD_MIN_LEVEL ? s.level : RUMBLE_LOAD_MIN_LEVEL;
  float rise  = (sum - s.level) / level;
  if (rise < RUMBLE_BUMP_MIN_RISE * 0.5f) s.armed = true;
  bool due = !s.hasHit || in.time - s.hitTime >= RUMBLE_LOAD_MIN_GAP || in.time < s.hitTime;
  bool flown = s.hasAir && in.time - s.airTime <= RUMBLE_LANDING_WINDOW && in.time >= s.airTime;
  bool hit   = false;
  if (s.armed && due && flown && sum - s.airLoad >= RUMBLE_LANDING_SPIKE) {
    float spike    = (sum - s.airLoad) / RUMBLE_LOAD_FULL_SPIKE;
    float air      = (float)(s.airTime - s.airStart) / RUMBLE_LANDING_FULL_AIR;
    float strength = RumbleClamp01(spike > air ? spike : air);
    if (strength > out.landing) out.landing = strength;
    hit      = true;
    s.hasAir = false;
    s.landed = true;
  } else if (s.armed && due && rise > RUMBLE_BUMP_MIN_RISE) {
    float strength = RumbleClamp01(rise / RUMBLE_BUMP_FULL_RISE);
    if (!out.bump || strength > out.bumpStrength) out.bumpStrength = strength;
    out.bump = true;
    hit      = true;
  }
  if (hit) {
    s.armed   = false;
    s.hasHit  = true;
    s.hitTime = in.time;
  }
  float k = (float)(in.time - s.time) / RUMBLE_LOAD_LEVEL_TIME;
  s.level += (sum - s.level) * (k > 1.0f ? 1.0f : k);
  s.time = in.time;
  RumbleTrackAir(s, in, sum);
}

// --- Kerbs (ticket 07): surface classes from the raw surface ids (RumbleSurfaces.h) ---
// A striped kerb (the kerb class) under either axle is a run of bump knocks, quicker with speed. No surface id marks a
// pavement kerb: SIDEWALK (16) turned out to be common road, so going up a pavement plays nothing (left out rather than
// faked). The knocks are a MW addition: the GC's road bumps are switched off in its shipped settings.

const float  RUMBLE_KERB_MIN_SPEED    = 3.0f;   // m/s; slower than this, kerbs are silent
const float  RUMBLE_KERB_FULL_SPEED   = 30.0f;  // m/s for the strongest knocks
const float  RUMBLE_KERB_SPACING      = 1.4f;   // m of strip between two knocks
const double RUMBLE_KERB_MIN_INTERVAL = 0.07;   // s, the GC double road bump's gap
const double RUMBLE_KERB_MAX_INTERVAL = 0.15;   // s

struct RumbleKerbState {
  bool   hasPrevious             = false;
  double previousTime            = 0.0;
  bool   onStrip                 = false;
  double hitTime                 = 0.0;
};

inline void RumbleKerbKnock(RumbleEvents& out, float strength) {
  if (!out.bump || strength > out.bumpStrength) out.bumpStrength = strength;
  out.bump = true;
}

inline void RumbleDetectKerb(RumbleKerbState& s, const RumbleDetectorInput& in, RumbleEvents& out) {
  int   cls[2] = {RumbleUG2SurfaceClassOf(in.car.surface[0]), RumbleUG2SurfaceClassOf(in.car.surface[1])};
  float speed  = in.snapshot.speed;
  bool  live   = RumbleIsLive(in.snapshot.state);
  bool  fresh  = s.hasPrevious && in.time - s.previousTime <= RUMBLE_DETECTOR_MAX_GAP && in.time >= s.previousTime;
  float t      = RumbleClamp01((speed - RUMBLE_KERB_MIN_SPEED) / (RUMBLE_KERB_FULL_SPEED - RUMBLE_KERB_MIN_SPEED));
  bool  moving = speed > RUMBLE_KERB_MIN_SPEED;

  // the strip: knock on entering it, then every RUMBLE_KERB_SPACING metres
  bool onStrip = live && moving && (cls[0] == kSurfaceKerb || cls[1] == kSurfaceKerb);
  if (onStrip) {
    double interval = RUMBLE_KERB_SPACING / speed;
    if (interval < RUMBLE_KERB_MIN_INTERVAL) interval = RUMBLE_KERB_MIN_INTERVAL;
    if (interval > RUMBLE_KERB_MAX_INTERVAL) interval = RUMBLE_KERB_MAX_INTERVAL;
    if (!s.onStrip || !fresh || in.time - s.hitTime >= interval - 1e-6 || in.time < s.hitTime) {
      RumbleKerbKnock(out, 0.2f + 0.6f * t);
      s.hitTime = in.time;
    }
  }

  s.onStrip          = onStrip;
  s.hasPrevious      = live;
  s.previousTime     = in.time;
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
  bool live    = RumbleIsLive(in.snapshot.state);
  if (live && s.hasPrevious && engaged && !s.wasEngaged) out.nosEngage = true;
  s.hasPrevious = live;
  s.wasEngaged  = engaged;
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
  RumbleImpactState impact;
  RumbleLoadState   load;
  RumbleKerbState   kerb;
  RumbleCollisionState collisions;
  RumbleGearState   gear;
  RumbleNosState    nos;
  RumbleShiftTimingState shiftTiming;
};

// forget every previous tick: the game layer calls it when it skips a tick (the reader faulted)
inline void RumbleResetDetectors(RumbleDetectorState& s) { s = RumbleDetectorState(); }

inline RumbleEvents RumbleDetectEvents(RumbleDetectorState& s, const RumbleDetectorInput& in) {
  RumbleEvents events = {};
  if (!RumbleIsAudible(in.snapshot.state)) {
    RumbleResetDetectors(s);
    return events;
  }
  RumbleDetectCollisions(s.collisions, s.impact, in, events);  // runs RumbleDetectImpact as its fallback
  RumbleDetectLoadSpike(s.load, in, events);
  RumbleDetectKerb(s.kerb, in, events);
  RumbleDetectGearShift(s.gear, in, events);
  RumbleDetectNos(s.nos, in, events);
  RumbleDetectShiftTiming(s.shiftTiming, in, events);
  return events;
}
