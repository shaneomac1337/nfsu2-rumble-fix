// Host-side tests for the drag shift-timing cue (ticket 12): the detector turns the game's own shift-timing state
// (the shift bonus and the gear-grind flag, docs/research/drag-shift-timing.md) into a Perfect or Miss cue. Driven
// through RumbleDetectEvents only.
#include "doctest.h"

#include "RumbleDetectors.h"

namespace {

const double TICK = 1.0 / 60.0;

// a tick of the player's car in a drag race, in the given raw gear (0 R, 1 N, 2 first ...)
RumbleDetectorInput Drag(double time, int rawGear, float shiftBonus = 0.0f, bool gearGrind = false,
                         RumbleGameState state = kRumbleDriving) {
  RumbleUG2Car car = {};
  car.driverType   = 1;
  car.velocity[0]  = 30.0f;
  car.speed        = 30.0f;
  car.gear         = rawGear;
  car.dragRace     = true;
  car.shiftBonus   = shiftBonus;
  car.gearGrind    = gearGrind;

  RumbleDetectorInput in = {};
  in.time                = time;
  in.car                 = car;
  in.snapshot            = RumbleMakeCarSnapshot(state, car);
  return in;
}

RumbleDetectorInput NotDrag(RumbleDetectorInput in) {
  in.car.dragRace = false;
  return in;
}

}  // namespace

TEST_CASE("a drag upshift the game rates Perfect Shift gives the Perfect cue, once") {
  RumbleDetectorState d;
  RumbleDetectEvents(d, Drag(0.0, 3));
  CHECK(RumbleDetectEvents(d, Drag(TICK, 4, 1.0f)).shiftCue == kShiftCuePerfect);
  CHECK(RumbleDetectEvents(d, Drag(2 * TICK, 4, 1.0f)).shiftCue == kShiftCueNone);
}

TEST_CASE("a gear grind (the game's Missed Shift) gives the Miss cue once, on its rising edge") {
  RumbleDetectorState d;
  RumbleDetectEvents(d, Drag(0.0, 3));
  CHECK(RumbleDetectEvents(d, Drag(TICK, 3, 0.0f, true)).shiftCue == kShiftCueMiss);
  for (int i = 2; i < 20; i++) CHECK(RumbleDetectEvents(d, Drag(i * TICK, 3, 0.0f, true)).shiftCue == kShiftCueNone);
  RumbleDetectEvents(d, Drag(20 * TICK, 3));
  CHECK(RumbleDetectEvents(d, Drag(21 * TICK, 3, 0.0f, true)).shiftCue == kShiftCueMiss);
}

TEST_CASE("Good, Short and Over Rev upshifts give no cue (the gear knock still plays)") {
  float bonuses[] = {0.5f, 0.0f, -1.0f};  // Good Shift, Short Shift, Over Rev
  for (float bonus : bonuses) {
    RumbleDetectorState d;
    RumbleDetectEvents(d, Drag(0.0, 3));
    RumbleEvents e = RumbleDetectEvents(d, Drag(TICK, 4, bonus));
    CHECK(e.shiftCue == kShiftCueNone);
    CHECK(e.gearShift);
  }
}

TEST_CASE("a downshift gives no cue, even with a Perfect bonus still stored") {
  RumbleDetectorState d;
  RumbleDetectEvents(d, Drag(0.0, 4, 1.0f));
  CHECK(RumbleDetectEvents(d, Drag(TICK, 3, 1.0f)).shiftCue == kShiftCueNone);
}

TEST_CASE("outside a drag race neither a Perfect bonus nor a grind gives a cue") {
  RumbleDetectorState d;
  RumbleDetectEvents(d, NotDrag(Drag(0.0, 3)));
  CHECK(RumbleDetectEvents(d, NotDrag(Drag(TICK, 4, 1.0f))).shiftCue == kShiftCueNone);
  CHECK(RumbleDetectEvents(d, NotDrag(Drag(2 * TICK, 4, 0.0f, true))).shiftCue == kShiftCueNone);
}

TEST_CASE("a grind already running when the race resumes, or after a long gap, is not a new Missed Shift") {
  RumbleDetectorState d;
  RumbleDetectEvents(d, Drag(0.0, 3));
  RumbleDetectEvents(d, Drag(TICK, 3, 0.0f, false, kRumblePaused));
  CHECK(RumbleDetectEvents(d, Drag(2 * TICK, 3, 0.0f, true)).shiftCue == kShiftCueNone);
  CHECK(RumbleDetectEvents(d, Drag(2 * TICK + 0.5, 4, 1.0f)).shiftCue == kShiftCueNone);
}

TEST_CASE("a gear value outside the HUD table is not an upshift") {
  RumbleDetectorState d;
  RumbleDetectEvents(d, Drag(0.0, 4, 1.0f));
  RumbleDetectEvents(d, Drag(TICK, -1, 1.0f));
  CHECK(RumbleDetectEvents(d, Drag(2 * TICK, 4, 1.0f)).shiftCue == kShiftCueNone);
  CHECK(RumbleDetectEvents(d, Drag(3 * TICK, 5, 1.0f)).shiftCue == kShiftCuePerfect);
}

namespace {

// the motors over the 0.25 s after an upshift with the given bonus, detector and effects together
int RightMotorAfterUpshift(float bonus) {
  RumbleSettings      settings;
  RumbleDetectorState d;
  RumbleEffects       fx;
  int                 total = 0;
  for (int i = 0; i <= 16; i++) {
    RumbleDetectorInput in = Drag(i * TICK, i == 0 ? 3 : 4, bonus);
    RumbleEvents        e  = RumbleDetectEvents(d, in);
    int                 right = fx.Update(in.snapshot, e, in.time, settings).right;
    if (i > 0) total += right;
  }
  return total;
}

}  // namespace

TEST_CASE("a Perfect upshift plays the cue on top of the gear knock, a Good one only the knock") {
  int good    = RightMotorAfterUpshift(0.5f);
  int perfect = RightMotorAfterUpshift(1.0f);
  CHECK(good > 0);
  CHECK(perfect > good);
}
