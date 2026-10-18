// Host-side tests for trigger rumble (ticket 11), through the whole UG2 path in one player: sampled ticks in, pad
// output out. LT follows braking slip, RT throttle slip and gear shifts. ImpulseTriggers decides between the trigger
// backend (Windows.Gaming.Input: motors and triggers on every gamepad) and plain XInput; auto takes the trigger backend
// only with exactly one real Xbox pad. TriggerIntensity and TriggerPedalScaling shape the triggers only. Every stop
// case zeroes the triggers.
#include "doctest.h"

#include "RumblePlayer.h"

namespace {

const double TICK = 1.0 / 60.0;

// XInput pads plus the Windows.Gaming.Input gamepads, as the trigger backend sees them
struct XboxPads : RumbleBackend {
  bool wgi   = true;   // Windows.Gaming.Input available
  int  count = 1;      // its gamepads
  bool steam = false;  // one of them is Steam Input's virtual pad

  int    left         = 0;  // last XInput values on pad 0
  int    right        = 0;
  int    triggerCalls = 0;
  double vib[4]       = {0, 0, 0, 0};  // last trigger-backend vibration: left, right, left trigger, right trigger

  bool SetMotors(int pad, int l, int r) override {
    if (pad == 0) {
      left  = l;
      right = r;
    }
    return true;
  }
  bool QueryTriggerPads(double, int& c, bool& s) override {
    c = count;
    s = steam;
    return wgi;
  }
  void SetTriggerPads(double l, double r, double lt, double rt) override {
    triggerCalls++;
    vib[0] = l;
    vib[1] = r;
    vib[2] = lt;
    vib[3] = rt;
  }

  bool TriggersSilent() const { return vib[2] == 0.0 && vib[3] == 0.0; }
  bool BackendSilent() const { return vib[0] == 0.0 && vib[1] == 0.0 && TriggersSilent(); }
};

RumbleUG2Globals Globals(RumbleGameState state) {
  RumbleUG2Globals g = {};
  g.flowManager      = state == kRumbleMenus ? 3 : 6;
  g.hasGameFlow      = true;
  g.gameFlow         = state == kRumblePaused ? 6 : 4;
  g.hasReplay        = true;
  g.replay           = state == kRumbleReplay ? 1 : 0;
  g.hasRaceStage     = true;
  g.raceStage        = state == kRumbleCountdown ? 3 : 4;
  return g;
}

// a live tick at a steady speed, all four wheels on the road and gripping
RumbleUG2Sample Rolling(double time, float speed, RumbleGameState state = kRumbleDriving) {
  RumbleUG2Sample s = {};
  s.time            = time;
  s.globals         = Globals(state);
  s.state           = RumbleClassifyGameState(s.globals);
  s.carRead         = true;
  s.car.driverType  = 1;
  s.car.velocity[0] = speed;
  s.car.speed       = speed;
  s.car.gear        = 3;
  for (int i = 0; i < 4; i++) s.car.ground[i] = 1;
  return s;
}

// braking at 30 m/s with every wheel dragging 12 m/s slower than the road
RumbleUG2Sample Braking(double time, float brake, RumbleGameState state = kRumbleDriving) {
  RumbleUG2Sample s = Rolling(time, 30.0f, state);
  s.car.brake       = brake;
  for (int i = 0; i < 4; i++) s.car.slip[i] = -12.0f;
  return s;
}

// a launch at 5 m/s, the rear wheels spinning 15 m/s faster than the road
RumbleUG2Sample Launch(double time, float gas) {
  RumbleUG2Sample s = Rolling(time, 5.0f);
  s.car.gas         = gas;
  s.car.slip[2] = s.car.slip[3] = 15.0f;
  return s;
}

struct Peak {
  double leftTrigger = 0, rightTrigger = 0;
  int    motors      = 0;  // strongest XInput motor
};

// plays `sample(t, pedal)` for a quarter second from `from`, returning the strongest output seen (the LT pulses on and
// off, so a single tick can land in a gap)
Peak Hold(RumblePlayer& player, XboxPads& pads, const RumbleSettings& s, RumbleUG2Sample (*sample)(double, float), float pedal,
          double from) {
  Peak peak;
  for (double t = from; t < from + 0.25; t += TICK) {
    player.Tick(sample(t, pedal), true, s, 0);
    if (pads.vib[2] > peak.leftTrigger) peak.leftTrigger = pads.vib[2];
    if (pads.vib[3] > peak.rightTrigger) peak.rightTrigger = pads.vib[3];
    int m = pads.left > pads.right ? pads.left : pads.right;
    if (m > peak.motors) peak.motors = m;
  }
  return peak;
}

RumbleUG2Sample Brake(double t, float pedal) { return Braking(t, pedal); }

}  // namespace

TEST_CASE("with one Xbox pad, locking the wheels under braking rumbles the left trigger, not the right") {
  RumbleSettings s;
  XboxPads       pads;
  RumblePlayer   player(pads);
  Peak           peak = Hold(player, pads, s, Brake, 1.0f, 0.0);
  CHECK(peak.leftTrigger > 0.0);
  CHECK(peak.rightTrigger == 0.0);
  CHECK(peak.motors == 0);  // the motors went with the triggers; XInput only got zeroed
}

TEST_CASE("with one Xbox pad, wheelspin on the throttle rumbles the right trigger, not the left") {
  RumbleSettings s;
  XboxPads       pads;
  RumblePlayer   player(pads);
  Peak           peak = Hold(player, pads, s, Launch, 1.0f, 0.0);
  CHECK(peak.rightTrigger > 0.0);
  CHECK(peak.leftTrigger == 0.0);
}

TEST_CASE("a gear change knocks the right trigger") {
  RumbleSettings  s;
  XboxPads        pads;
  RumblePlayer    player(pads);
  RumbleUG2Sample before = Rolling(0.0, 20.0f);
  player.Tick(before, true, s, 0);
  CHECK(pads.vib[3] == 0.0);
  RumbleUG2Sample after = Rolling(TICK, 20.0f);
  after.car.gear        = 4;
  player.Tick(after, true, s, 0);
  CHECK(pads.vib[3] > 0.0);
  CHECK(pads.vib[2] == 0.0);
}

TEST_CASE("auto mode falls back to plain rumble when a second pad connects, and zeroes the triggers it leaves") {
  RumbleSettings s;
  XboxPads       pads;
  RumblePlayer   player(pads);
  CHECK(Hold(player, pads, s, Brake, 1.0f, 0.0).leftTrigger > 0.0);
  pads.count = 2;
  Peak after = Hold(player, pads, s, Brake, 1.0f, 0.25);
  CHECK(pads.BackendSilent());
  CHECK(after.motors > 0);  // the lockup carries on, on pad 0's motors

  pads.count = 1;  // unplugged again: back on the triggers
  CHECK(Hold(player, pads, s, Brake, 1.0f, 0.5).leftTrigger > 0.0);
}

TEST_CASE("auto mode stays on plain rumble with Steam's virtual pad, without Windows.Gaming.Input, or with no gamepad") {
  RumbleSettings s;
  for (int setup = 0; setup < 3; setup++) {
    XboxPads pads;
    if (setup == 0) pads.steam = true;
    if (setup == 1) pads.wgi = false;
    if (setup == 2) pads.count = 0;
    RumblePlayer player(pads);
    CHECK(Hold(player, pads, s, Brake, 1.0f, 0.0).motors > 0);
    CHECK(pads.triggerCalls == 0);
  }
}

TEST_CASE("ImpulseTriggers = 1 drives the triggers on every gamepad, Steam's included") {
  RumbleSettings s;
  s.impulseTriggers = kTriggersOn;
  XboxPads pads;
  pads.count = 2;
  pads.steam = true;
  RumblePlayer player(pads);
  Peak peak = Hold(player, pads, s, Brake, 1.0f, 0.0);
  CHECK(peak.leftTrigger > 0.0);
  CHECK(peak.motors == 0);
}

TEST_CASE("ImpulseTriggers = 0 keeps everything on plain rumble, even with one Xbox pad") {
  RumbleSettings s;
  s.impulseTriggers = kTriggersOff;
  XboxPads     pads;
  RumblePlayer player(pads);
  CHECK(Hold(player, pads, s, Brake, 1.0f, 0.0).motors > 0);
  CHECK(pads.triggerCalls == 0);
}

TEST_CASE("TriggerIntensity scales the triggers and leaves the motors alone") {
  RumbleSettings normal, half, none;
  half.triggerIntensity = 0.5f;
  none.triggerIntensity = 0.0f;
  XboxPads     a, b, c;
  RumblePlayer pa(a), pb(b), pc(c);
  Peak         full = Hold(pa, a, normal, Brake, 1.0f, 0.0);
  Peak         halved = Hold(pb, b, half, Brake, 1.0f, 0.0);
  Peak         off    = Hold(pc, c, none, Brake, 1.0f, 0.0);
  CHECK(halved.leftTrigger == doctest::Approx(full.leftTrigger / 2).epsilon(0.03));
  CHECK(off.leftTrigger == 0.0);
  CHECK(b.vib[0] == a.vib[0]);  // the motors on the same path match
  CHECK(c.vib[0] == a.vib[0]);
}

TEST_CASE("pedal scaling makes a light brake press rumble the trigger less than a full one; off, both are equal") {
  RumbleSettings scaled, flat;
  flat.triggerPedalScaling = false;
  XboxPads     a, b, c, d;
  RumblePlayer pa(a), pb(b), pc(c), pd(d);
  double       lightScaled = Hold(pa, a, scaled, Brake, 0.4f, 0.0).leftTrigger;
  double       fullScaled  = Hold(pb, b, scaled, Brake, 1.0f, 0.0).leftTrigger;
  double       lightFlat   = Hold(pc, c, flat, Brake, 0.4f, 0.0).leftTrigger;
  double       fullFlat    = Hold(pd, d, flat, Brake, 1.0f, 0.0).leftTrigger;
  CHECK(lightScaled > 0.0);
  CHECK(lightScaled < fullScaled);
  CHECK(lightFlat == fullFlat);
  CHECK(fullFlat == doctest::Approx(fullScaled).epsilon(0.02));  // a floored pedal is full either way
}

TEST_CASE("pedal scaling also follows the throttle on the right trigger") {
  RumbleSettings scaled;
  XboxPads       a, b;
  RumblePlayer   pa(a), pb(b);
  double         light = Hold(pa, a, scaled, Launch, 0.4f, 0.0).rightTrigger;
  double         full  = Hold(pb, b, scaled, Launch, 1.0f, 0.0).rightTrigger;
  CHECK(light > 0.0);
  CHECK(light < full);
}

// --- every stop case from ticket 06 zeroes the triggers ---

namespace {
// braking hard with one Xbox pad until the left trigger is rumbling; returns the time of that tick
double LockUp(RumblePlayer& player, XboxPads& pads, const RumbleSettings& s) {
  double t = 0.0;
  for (;; t += TICK) {
    player.Tick(Braking(t, 1.0f), true, s, 0);
    if (pads.vib[2] > 0.0 || t > 0.25) break;
  }
  REQUIRE(pads.vib[2] > 0.0);
  return t;
}
}  // namespace

TEST_CASE("pausing, the menus and a replay silence the triggers on the next tick") {
  RumbleGameState states[] = {kRumblePaused, kRumbleMenus, kRumbleReplay};
  for (int i = 0; i < 3; i++) {
    RumbleSettings s;
    XboxPads       pads;
    RumblePlayer   player(pads);
    LockUp(player, pads, s);
    player.Tick(Braking(0.3, 1.0f, states[i]), true, s, 0);
    CHECK(pads.BackendSilent());
  }
}

TEST_CASE("the countdown keeps the triggers silent") {
  RumbleSettings s;
  XboxPads       pads;
  RumblePlayer   player(pads);
  LockUp(player, pads, s);
  for (double t = 0.3; t < 0.6; t += TICK) {
    player.Tick(Braking(t, 1.0f, kRumbleCountdown), true, s, 0);
    CHECK(pads.TriggersSilent());
  }
}

TEST_CASE("losing focus silences the triggers, on a tick or from the watchdog between ticks") {
  RumbleSettings s;
  {
    XboxPads     pads;
    RumblePlayer player(pads);
    LockUp(player, pads, s);
    player.Tick(Braking(0.3, 1.0f), false, s, 0);
    CHECK(pads.BackendSilent());
  }
  {
    XboxPads     pads;
    RumblePlayer player(pads);
    LockUp(player, pads, s);
    player.Watchdog(0.26, false, s);
    CHECK(pads.BackendSilent());
  }
}

TEST_CASE("the watchdog silences the triggers when the ticks stop, or the car read faults") {
  RumbleSettings s;
  {
    XboxPads     pads;
    RumblePlayer player(pads);
    double last = LockUp(player, pads, s);
    player.Watchdog(last + RUMBLE_WATCHDOG_TIMEOUT - 0.05, true, s);
    CHECK(pads.vib[2] > 0.0);  // still inside the timeout
    player.Watchdog(last + RUMBLE_WATCHDOG_TIMEOUT + 0.05, true, s);
    CHECK(pads.BackendSilent());
  }
  {
    XboxPads     pads;
    RumblePlayer player(pads);
    LockUp(player, pads, s);
    RumbleUG2Sample fault = Braking(0.3, 1.0f);
    fault.carRead         = false;
    for (double t = 0.3; t < 0.6; t += TICK) {
      fault.time = t;
      player.Tick(fault, true, s, 0);
      player.Watchdog(t, true, s);
    }
    CHECK(pads.BackendSilent());
  }
}

TEST_CASE("Stop and stop-all silence the triggers") {
  RumbleSettings s;
  {
    XboxPads     pads;
    RumblePlayer player(pads);
    LockUp(player, pads, s);
    player.Stop(0.3, s);
    CHECK(pads.BackendSilent());
  }
  {
    XboxPads     pads;
    RumblePlayer player(pads);
    LockUp(player, pads, s);
    RumbleStopAllPads(pads, s);
    CHECK(pads.BackendSilent());
    // and the player resends once the lockup carries on
    player.Tick(Braking(0.3, 1.0f), true, s, 0);
    Hold(player, pads, s, Brake, 1.0f, 0.3);
    CHECK(pads.triggerCalls > 2);
  }
}

TEST_CASE("stop-all from DLL detach zeroes the XInput motors of a pad played through the trigger backend") {
  RumbleSettings s;
  XboxPads       pads;
  RumblePlayer   player(pads);
  LockUp(player, pads, s);
  REQUIRE_FALSE(pads.BackendSilent());
  pads.left = pads.right = -1;  // forget what XInput last got
  int calls              = pads.triggerCalls;
  RumbleStopAllPads(pads, s, true);
  CHECK(pads.left == 0);
  CHECK(pads.right == 0);
  CHECK(pads.triggerCalls == calls);  // no Windows.Gaming.Input under the loader lock
}
