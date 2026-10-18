// Host-side tests for NOS (ticket 09): the engage edge in the detectors, and the kick and sustain on the pad through
// the whole player. A fake backend stands in for XInput.
#include "doctest.h"

#include "RumblePlayer.h"

namespace {

const double TICK = 1.0 / 60.0;

// a tick of the player's car at 40 m/s; nosStart is the nitrous start tick (0 = not burning)
RumbleUG2Sample NosSample(double time, int nosStart, RumbleGameState state = kRumbleDriving) {
  RumbleUG2Sample s     = {};
  s.time                = time;
  s.globals.flowManager = state == kRumbleMenus ? 3 : 6;
  s.globals.hasGameFlow = true;
  s.globals.gameFlow    = state == kRumblePaused ? 6 : 4;
  s.state               = RumbleClassifyGameState(s.globals);
  s.carRead             = true;
  s.car.driverType      = 1;
  s.car.velocity[0]     = 40.0f;
  s.car.speed           = 40.0f;
  s.car.gear            = 5;
  s.car.nosStart        = nosStart;
  return s;
}

RumbleDetectorInput NosAt(double time, int nosStart, RumbleGameState state = kRumbleDriving) {
  RumbleUG2Sample     s  = NosSample(time, nosStart, state);
  RumbleDetectorInput in = {};
  in.time                = time;
  in.car                 = s.car;
  in.snapshot            = RumbleMakeCarSnapshot(s.state, s.car);
  return in;
}

struct Pads : RumbleBackend {
  int left[RUMBLE_MAX_PADS]  = {};
  int right[RUMBLE_MAX_PADS] = {};

  bool SetMotors(int pad, int l, int r) override {
    left[pad]  = l;
    right[pad] = r;
    return true;
  }
  bool QueryTriggerPads(double, int&, bool&) override { return false; }
  void SetTriggerPads(double, double, double, double) override {}
};

const int START = 90000;  // some clock tick

}  // namespace

// --- detector ---

TEST_CASE("NOS starting to burn is an engage on that tick") {
  RumbleDetectorState d;
  CHECK_FALSE(RumbleDetectEvents(d, NosAt(0.0, 0)).nosEngage);
  CHECK(RumbleDetectEvents(d, NosAt(TICK, START)).nosEngage);
}

TEST_CASE("NOS held burning is not engaged again") {
  RumbleDetectorState d;
  RumbleDetectEvents(d, NosAt(0.0, 0));
  REQUIRE(RumbleDetectEvents(d, NosAt(TICK, START)).nosEngage);
  for (int i = 2; i < 300; i++) CHECK_FALSE(RumbleDetectEvents(d, NosAt(i * TICK, START)).nosEngage);
}

TEST_CASE("each burst of NOS is its own engage") {
  RumbleDetectorState d;
  RumbleDetectEvents(d, NosAt(0.0, 0));
  CHECK(RumbleDetectEvents(d, NosAt(TICK, START)).nosEngage);
  CHECK_FALSE(RumbleDetectEvents(d, NosAt(2 * TICK, 0)).nosEngage);
  CHECK(RumbleDetectEvents(d, NosAt(3 * TICK, START + 3)).nosEngage);
}

TEST_CASE("NOS already burning on the first live tick, as after a pause, is not an engage") {
  RumbleDetectorState d;
  CHECK_FALSE(RumbleDetectEvents(d, NosAt(0.0, START)).nosEngage);

  RumbleDetectorState paused;
  RumbleDetectEvents(paused, NosAt(0.0, 0));
  CHECK_FALSE(RumbleDetectEvents(paused, NosAt(TICK, START, kRumblePaused)).nosEngage);
  CHECK_FALSE(RumbleDetectEvents(paused, NosAt(2 * TICK, START)).nosEngage);

  RumbleDetectorState skipped;
  RumbleDetectEvents(skipped, NosAt(0.0, 0));
  RumbleResetDetectors(skipped);
  CHECK_FALSE(RumbleDetectEvents(skipped, NosAt(TICK, START)).nosEngage);
}

// --- on the pad ---

TEST_CASE("engaging NOS kicks the pad, then a light-motor sustain while it burns, then nothing once it ends") {
  RumbleSettings s;
  Pads           pads;
  RumblePlayer   player(pads);
  player.Tick(NosSample(0.0, 0), true, s, 0);
  REQUIRE(pads.left[0] == 0);

  player.Tick(NosSample(TICK, START), true, s, 0);
  int kick = pads.left[0];
  CHECK(kick > 0);

  // well past the kick, still burning: the sustain on the light motor; its heavy share is under the heavy motor's floor
  double t = 2 * TICK;
  for (; t < 1.5; t += TICK) player.Tick(NosSample(t, START), true, s, 0);
  CHECK(pads.left[0] == 0);
  CHECK(pads.right[0] > 0);

  // the burn ends (released or run out): the sustain stops at once
  player.Tick(NosSample(t, 0), true, s, 0);
  CHECK(pads.left[0] == 0);
  CHECK(pads.right[0] == 0);
}

TEST_CASE("NOS that is already burning when driving resumes gives the sustain but no kick") {
  RumbleSettings s;
  Pads           withKick, held;
  RumblePlayer   engaged(withKick), resumed(held);
  engaged.Tick(NosSample(0.0, 0), true, s, 0);
  resumed.Tick(NosSample(0.0, START, kRumblePaused), true, s, 0);
  int kickPeak = 0, heldPeak = 0, heldLight = 0;
  for (int i = 1; i <= 30; i++) {
    engaged.Tick(NosSample(i * TICK, START), true, s, 0);
    resumed.Tick(NosSample(i * TICK, START), true, s, 0);
    if (withKick.left[0] > kickPeak) kickPeak = withKick.left[0];
    if (held.left[0] > heldPeak) heldPeak = held.left[0];
    if (held.right[0] > heldLight) heldLight = held.right[0];
  }
  CHECK(kickPeak > 0);
  CHECK(heldPeak == 0);  // no kick on the heavy motor, only the sustain on the light one
  CHECK(heldLight > 0);
}
