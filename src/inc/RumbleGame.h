/*
// clang-format off
//
//    MIT License
//    Rumble: Copyright (c) 2026 Martin Penkava
//
// clang-format on
*/

// The pure half of the UG2 game layer: the raw values the reader takes from game memory, what game state they mean,
// once-per-frame sampling, the mapping into the core's car snapshot and the telemetry log lines. No Windows headers
// and no game memory, so the host tests drive it. The reader that fills these structs is CarReader.cpp in the ASI.
//
// Addresses and names: troikoss/nfsu2-re @ 1087484 (MIT), https://github.com/troikoss/nfsu2-re
// Gates and offsets: docs/research/pc-tick-hook.md and docs/research/car-snapshot.md.

#pragma once

#include <stdio.h>

#include <string>

#include "RumbleCollisions.h"
#include "RumbleCore.h"
#include "RumbleSurfaces.h"

// The game-state globals as read this tick. has* is false when the pointer on the way is null; the value is then 0.
struct RumbleUG2Globals {
  int  flowManager;  // *0x8654A4 GameFlowManager state: 6 RACING, 3 IN_FRONTEND
  bool hasGameFlow;
  int  gameFlow;  // **0x8900D8: 4 live, 6 pause or in-game menu
  bool hasReplay;
  int  replay;  // **0x8650B8: != 0 during replay playback (candidate)
  bool hasRaceStage;
  int  raceStage;  // **0x890118: 1 FLYBY, 2 PRERACE (both the intro), 3 COUNTDOWN, 4 RACING
};

inline RumbleGameState RumbleClassifyGameState(const RumbleUG2Globals& g) {
  if (g.flowManager != 6) return kRumbleMenus;
  if (!g.hasGameFlow || g.gameFlow != 4) return kRumblePaused;
  if (g.hasReplay && g.replay != 0) return kRumbleReplay;
  // the GC rumbles nowhere in the fly-by and pre-race intro, and only the engine in the countdown (gc-rumble.md §5.2)
  if (g.hasRaceStage && (g.raceStage == 1 || g.raceStage == 2)) return kRumbleIntro;
  if (g.hasRaceStage && g.raceStage == 3) return kRumbleCountdown;
  return kRumbleDriving;
}

// Once-per-frame sampling. 0x406460 runs twice a frame for a driver-type-2 car (docs/research/pc-tick-hook.md 3.3), so
// the reader takes the snapshot on the first call per car and frame. frame: the main-loop counter collisionFrame7FB724
// (*0x7FB724), which the main loop bumps once per pass (0x57a0e0).
class RumbleFrameGate {
 public:
  bool First(const void* car, unsigned frame) {
    for (int i = 0; i < kSlots; i++) {
      if (slot_[i].car != car) continue;
      if (slot_[i].frame == frame) return false;
      slot_[i].frame = frame;
      return true;
    }
    // a car not seen yet takes the oldest slot (split screen has two human cars)
    slot_[next_].car   = car;
    slot_[next_].frame = frame;
    next_              = (next_ + 1) % kSlots;
    return true;
  }

 private:
  static const int kSlots = 2;
  struct Slot {
    const void* car;
    unsigned    frame;
  };
  Slot slot_[kSlots] = {};
  int  next_         = 0;
};

// The player's car as read this tick (car = *(void**)HumanSteering). Field status: docs/research/car-snapshot.md.
struct RumbleUG2Car {
  int           driverType;      // car+0x24: 1 human, 2 AI with an embedded human input (autopilot?)
  float         velocity[3];     // car+0x70, m/s; the game's FF takes its length as the speed
  float         speed;           // car+0x42C, m/s, signed (negative reversing)
  int           gear;            // car+0x434: 0 R, 1 N, 2 first ... (HUD letters at 0x7F66A4)
  bool          pendingShift;    // HasPendingShift 0x5ECD70: *(*(*(car+0x34)+0x4C)+0x48) != 0
  float         rpm;             // car+0x440, the RPM the pedals and the HUD gauge use
  float         gas;             // car->input30 (car+0x30) +0x20C, 0-1
  float         handBrake;       // input +0x210, 0-1 (candidate)
  float         brake;           // input +0x214, 0-1 (candidate)
  float         load[4];         // car+0x350+4i: each tyre's normal load (wheel+0x164), in mass x m/s^2; 0 in the air
  float         mass;            // *(car+0x20)+0x110: the body's mass (MoverBody::RefreshParameters 0x59B940)
  unsigned char surfaceFlag[2];  // car+0x390/+0x391; the FF stops its effect 9 while either is set
  int           surface[2];      // car+0x394/+0x398 surface ids; 13 + speed above 23 m/s makes the FF rumble
  // tyres (ticket 10): per wheel, 0-1 front, 2-3 rear; the mover's export 0x5A5540 copies them from each wheel
  unsigned char ground[4];  // car+0x390+i: the wheel touches the road (wheel+0x11C); 0-1 are surfaceFlag
  float         slip[4];    // car+0x3B4+8i, m/s: wheel speed - road speed (wheel+0x100), 0 while it grips
  float         skid[4];    // car+0x3B8+8i, m/s: sideways speed at the contact patch (wheel+0x104)
  float         maxRpm;          // *(car+0x20)+0x1F8: the HUD rev gauge's full scale (0x4AA0E0 divides by it); 0 if unread
  // NOS (ticket 09): the car's nitrous state sits at car+0x40 (docs/research/nos.md)
  int nosStart;  // car+0x460 (nitrous +0x420): clock tick the burn started; 0 or 0x7FFFFFFF = not burning
  int nosLeft;   // car+0x45C (nitrous +0x41C): capacity left in ticks, banked when a burn ends
  // drag shift timing (ticket 12, docs/research/drag-shift-timing.md); drivetrain = *(*(car+0x34)+0x4C)
  bool  dragRace;    // 0x4018F0: *(char*)0x89E7D8 || *(int*)0x890108, the flags that pick the drag HUD
  float shiftBonus;  // GetShiftBonus 0x5ECEA0: drivetrain+0x68; 1 / 0.85 Perfect, 0.5 Good, 0 Short, -1 Over Rev
  bool  gearGrind;   // IsGrindingGears 0x5ECE20: drivetrain+0x5C > 0, the HUD's "Missed Shift!"
};

const int RUMBLE_UG2_DRIVER_HUMAN = 1;  // car+0x24: the player drives the car with their own input
const int RUMBLE_UG2_DRIVER_DRAG  = 2;  // the AI wrapping the human input: in a drag race, the game steering for the player

// Only the human driver type rumbles, and type 2 in a drag race. In type 2 an AI driver wraps the human input and
// drives the car itself (the player update switches to it on player state 3; docs/research/pc-tick-hook.md §3.3),
// so a state that would play becomes kRumbleAutopilot, which is silent. A drag race is the exception: the game steers
// there while the player shifts, and the first drag race in telemetry (2026-10-18) ran the whole run from the green
// light in type 2, so it played nothing at all. Type 2 has not been seen outside a drag race so far.
inline RumbleGameState RumbleClassifyDriver(RumbleGameState state, const RumbleUG2Car& car) {
  bool driven = car.driverType == RUMBLE_UG2_DRIVER_HUMAN || (car.dragRace && car.driverType == RUMBLE_UG2_DRIVER_DRAG);
  if (RumbleIsAudible(state) && !driven) return kRumbleAutopilot;
  return state;
}

// StartNitrous 0x59FAF0 sets the start tick, FinishNitrous 0x592500 clears it; troikoss's IsTickSet
inline bool RumbleUG2NosEngaged(const RumbleUG2Car& car) { return car.nosStart != 0 && car.nosStart != 0x7FFFFFFF; }

// Tyres (ticket 10): contact, slip and skid per wheel. The game's slip is wheel minus road speed along the car's
// heading, so reversing flips it; the snapshot wants + wheelspin, - braking whichever way the car rolls. A wheel off
// the road neither slips nor skids, as the game lays no skid mark for it.
const float RUMBLE_REVERSING_SPEED = -1.0f;  // m/s, signed speed below which the car rolls backwards

inline void RumbleMapTyres(const RumbleUG2Car& car, RumbleCarSnapshot& s) {
  float direction = car.speed < RUMBLE_REVERSING_SPEED ? -1.0f : 1.0f;
  for (int i = 0; i < 4; i++) {
    s.onGround[i] = car.ground[i] != 0;
    s.slip[i]     = s.onGround[i] ? car.slip[i] * direction : 0.0f;
    s.skid[i]     = s.onGround[i] ? car.skid[i] : 0.0f;
  }
}

// Wheel loads (ticket 15): the tyre loads come in the body's mass units x m/s^2. At rest on flat ground the four sum
// to mass x bodyGravity (0x7FBEF0 = 9.8, the weight VehicleMover::RefreshLoads 0x5AB990 preloads the springs with), so
// dividing by that gives each wheel's share of the car's weight: 0.25 a wheel at rest, a sum of 1, and 2 for a wheel
// landing with twice the car's weight on it. The share does not depend on the mass unit (kg or tonnes).
const float RUMBLE_UG2_GRAVITY = 9.8f;

//
// Cornering: wheels 0 and 3 are one side of the car, 1 and 2 the other. On the first three drives with loads
// (2026-10-18) the 0+3 against 1+2 split tracked the front tyres' sideways speed (correlation 0.73-0.76), the 0+2
// against 1+3 split did not (0.10-0.22). Which side is which doesn't matter: the share is unsigned.
const float RUMBLE_UG2_MIN_LOAD = 0.2f;  // car weights; a lighter total (in the air, mostly) has no cornering

inline void RumbleMapLoads(const RumbleUG2Car& car, RumbleCarSnapshot& s) {
  float weight = car.mass * RUMBLE_UG2_GRAVITY;
  for (int i = 0; i < 4; i++) s.load[i] = weight > 0.0f ? car.load[i] / weight : 0.0f;
  float total = s.load[0] + s.load[1] + s.load[2] + s.load[3];
  s.cornering = total > RUMBLE_UG2_MIN_LOAD ? RumbleClamp01(fabsf((s.load[0] + s.load[3]) - (s.load[1] + s.load[2])) / total) : 0.0f;
}

// The core's car snapshot from the raw car: the tyres (and onGround) come from RumbleMapTyres, the surface classes
// from the raw surface ids (RumbleSurfaces.h).
inline RumbleCarSnapshot RumbleMakeCarSnapshot(RumbleGameState state, const RumbleUG2Car& car) {
  RumbleCarSnapshot s = {};
  s.state             = state;
  s.speed     = sqrtf(car.velocity[0] * car.velocity[0] + car.velocity[1] * car.velocity[1] + car.velocity[2] * car.velocity[2]);
  s.gas       = car.gas;
  s.brake     = car.brake;
  s.handBrake = car.handBrake;
  s.rpm       = car.rpm;
  s.maxRpm    = car.maxRpm;
  s.dragRace  = car.dragRace;
  s.gear      = car.gear - 1;
  s.nWheels   = 4;
  RumbleMapLoads(car, s);
  s.nosEngaged = RumbleUG2NosEngaged(car);
  RumbleMapTyres(car, s);
  // surfaces (ticket 07): the class of each raw id (RumbleSurfaces.h), +0x394 on wheels 0-1 and +0x398 on 2-3 (taken
  // as front and rear, unconfirmed); contact comes from the ground bytes (RumbleMapTyres), not from the id
  for (int i = 0; i < 4; i++) s.surface[i] = RumbleUG2SurfaceClassOf(car.surface[i / 2]);
  return s;
}

// One telemetry line's worth: the tick, the globals and the car, or carRead = false when the reader faulted, then the
// focus and the detected events the tick produced.
struct RumbleUG2Sample {
  double           time;    // s, RumbleGetTime()
  unsigned         frame;   // *0x7FB724
  int              device;  // the tick's input-device slot
  RumbleUG2Globals globals;
  RumbleGameState  state;
  bool             carRead;
  RumbleUG2Car     car;
  bool             focused;  // the game window was the foreground window
  RumbleEvents     events;   // what the detectors made of this tick
  RumbleCollisionFrame collisions;  // the contacts on the player's car since the last tick (ticket 13)
  RumbleLevels     sent;          // what the pad was left at after the tick (RumbleDevice::Sent), 0-65535
  bool             sentTriggers;  // and whether that went through the trigger backend (else XInput)
};

inline const char* RumbleShiftCueName(RumbleShiftCue cue) {
  switch (cue) {
    case kShiftCueNone: return "none";
    case kShiftCuePerfect: return "perfect";
    case kShiftCueMiss: return "miss";
  }
  return "?";
}

inline const char* RumbleGameStateName(RumbleGameState state) {
  switch (state) {
    case kRumbleMenus: return "menus";
    case kRumblePaused: return "paused";
    case kRumbleReplay: return "replay";
    case kRumbleIntro: return "intro";
    case kRumbleAutopilot: return "autopilot";
    case kRumbleCountdown: return "countdown";
    case kRumbleDriving: return "driving";
  }
  return "?";
}

// The logger buffers its file and flushes when this says so.
inline bool RumbleTelemetryFlushDue(double lastFlush, double now) { return now - lastFlush >= 0.5 || now < lastFlush; }

// CSV: one header line, then one line per sampled tick, in this column order.
inline std::string RumbleTelemetryHeader() {
  return "time,frame,device,state,flow,gameFlow,replay,raceStage,dragRace,shiftBonus,gearGrind,"
         "driverType,speed,speed42C,vx,vy,vz,gear,pendingShift,"
         "rpm,gas,brake,handBrake,load0,load1,load2,load3,mass,surface0,surface1,surfaceFlag0,surfaceFlag1,nosEngaged,"
         "nosStart,nosLeft,focused,impact,landing,bump,bumpStrength,scrapeSpeed,gearShift,nosEngage,shiftCue"
         ",contacts,hitInput,hitKind,slide"
         ",ground0,ground1,ground2,ground3,slip0,slip1,slip2,slip3,skid0,skid1,skid2,skid3"
         ",outHeavy,outLight,outLT,outRT,outPath";
}

// the drag shift-timing state (ticket 12), between the globals and the car columns: blank when the reader faulted
inline std::string RumbleTelemetryShiftTiming(const RumbleUG2Sample& s) {
  if (!s.carRead) return std::string(3, ',');
  char buf[48];
  snprintf(buf, sizeof(buf), "%d,%.3f,%d,", s.car.dragRace ? 1 : 0, s.car.shiftBonus, s.car.gearGrind ? 1 : 0);
  return buf;
}

// NOS (ticket 09): the snapshot's flag, then the raw start tick and capacity left it comes from
inline std::string RumbleTelemetryNos(const RumbleUG2Car& c) {
  char buf[48];
  snprintf(buf, sizeof(buf), ",%d,%d,%d", RumbleUG2NosEngaged(c) ? 1 : 0, c.nosStart, c.nosLeft);
  return buf;
}

// the raw tyre columns (ticket 10): blank when the reader faulted
inline std::string RumbleTelemetryTyres(const RumbleUG2Sample& s) {
  if (!s.carRead) return std::string(12, ',');
  char                buf[192];
  const RumbleUG2Car& c = s.car;
  snprintf(buf, sizeof(buf), ",%d,%d,%d,%d,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f", c.ground[0], c.ground[1],
           c.ground[2], c.ground[3], c.slip[0], c.slip[1], c.slip[2], c.slip[3], c.skid[0], c.skid[1], c.skid[2],
           c.skid[3]);
  return buf;
}

// the focus and every RumbleEvents field, so a detector that fills one shows up without touching the log
inline std::string RumbleTelemetryEvents(const RumbleUG2Sample& s) {
  char                buf[160];
  const RumbleEvents& e = s.events;
  snprintf(buf, sizeof(buf), ",%d,%.3f,%.3f,%d,%.3f,%.3f,%d,%d,%s", s.focused ? 1 : 0, e.impact, e.landing,
           e.bump ? 1 : 0, e.bumpStrength, e.scrapeSpeed, e.gearShift ? 1 : 0, e.nosEngage ? 1 : 0,
           RumbleShiftCueName(e.shiftCue));
  return buf;
}

// the tick's contacts on the player's car (ticket 13), between the event and the tyre columns
inline std::string RumbleTelemetryCollisions(const RumbleUG2Sample& s) {
  char                        buf[96];
  const RumbleCollisionFrame& c = s.collisions;
  snprintf(buf, sizeof(buf), ",%d,%.3f,%s,%.3f", c.contacts, c.hitInput, RumbleHitKindName(c.hitKind), c.slideSpeed);
  return buf;
}

// the levels the pad was left at, in percent ("-" when not known), and the path: the last columns, also when the
// reader faulted
inline std::string RumbleTelemetryOutput(const RumbleUG2Sample& s) {
  auto pct = [](int v) { return v < 0 ? std::string("-") : std::to_string(RumblePercentOf(v)); };
  return "," + pct(s.sent.left) + "," + pct(s.sent.right) + "," + pct(s.sent.leftTrigger) + "," +
         pct(s.sent.rightTrigger) + "," + (s.sentTriggers ? "triggers" : "xinput");
}

inline std::string RumbleTelemetryLine(const RumbleUG2Sample& s) {
  char buf[512];
  auto global = [](bool has, int value) { return has ? std::to_string(value) : std::string("-"); };

  snprintf(buf, sizeof(buf), "%.3f,%u,%d,%s,%d,", s.time, s.frame, s.device, RumbleGameStateName(s.state),
           s.globals.flowManager);
  std::string line = buf;
  line += global(s.globals.hasGameFlow, s.globals.gameFlow) + ",";
  line += global(s.globals.hasReplay, s.globals.replay) + ",";
  line += global(s.globals.hasRaceStage, s.globals.raceStage) + ",";
  line += RumbleTelemetryShiftTiming(s);

  // the 24 car columns: blank when the reader faulted
  if (!s.carRead)
    return line + std::string(23, ',') + RumbleTelemetryEvents(s) + RumbleTelemetryCollisions(s) +
           RumbleTelemetryTyres(s) + RumbleTelemetryOutput(s);

  const RumbleUG2Car& c     = s.car;
  RumbleCarSnapshot   snap  = RumbleMakeCarSnapshot(s.state, c);
  snprintf(buf, sizeof(buf),
           "%d,%.3f,%.3f,%.3f,%.3f,%.3f,%d,%d,%.1f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.1f,%d,%d,%d,%d", c.driverType,
           snap.speed, c.speed, c.velocity[0], c.velocity[1], c.velocity[2], c.gear, c.pendingShift ? 1 : 0, c.rpm,
           c.gas, c.brake, c.handBrake, c.load[0], c.load[1], c.load[2], c.load[3], c.mass, c.surface[0], c.surface[1],
           c.surfaceFlag[0], c.surfaceFlag[1]);
  return line + buf + RumbleTelemetryNos(c) + RumbleTelemetryEvents(s) + RumbleTelemetryCollisions(s) +
         RumbleTelemetryTyres(s) + RumbleTelemetryOutput(s);
}
