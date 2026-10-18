// Host-side tests for the Car effects (ticket 08): the gear-shift detector, the gear knock presets, the engine texture
// and the countdown rule. Detectors are driven through RumbleDetectEvents, effects through RumbleEffects::Update.
#include "doctest.h"

#include "RumbleDetectors.h"
#include "RumbleTestFloor.h"

namespace {

const double TICK = 1.0 / 60.0;

// a tick of the player's car in the given raw gear (0 R, 1 N, 2 first ...)
RumbleDetectorInput InGear(double time, int rawGear, RumbleGameState state = kRumbleDriving) {
  RumbleUG2Car car = {};
  car.driverType   = 1;
  car.velocity[0]  = 20.0f;
  car.speed        = 20.0f;
  car.gear         = rawGear;

  RumbleDetectorInput in = {};
  in.time                = time;
  in.car                 = car;
  in.snapshot            = RumbleMakeCarSnapshot(state, car);
  return in;
}

}  // namespace

// --- gear-shift detector ---

TEST_CASE("a steady gear never knocks") {
  RumbleDetectorState d;
  for (int i = 0; i < 120; i++) CHECK_FALSE(RumbleDetectEvents(d, InGear(i * TICK, 3)).gearShift);
}

TEST_CASE("an upshift and a downshift each knock once, on the tick the gear changes") {
  RumbleDetectorState d;
  RumbleDetectEvents(d, InGear(0.0, 3));
  CHECK(RumbleDetectEvents(d, InGear(TICK, 4)).gearShift);
  CHECK_FALSE(RumbleDetectEvents(d, InGear(2 * TICK, 4)).gearShift);
  CHECK(RumbleDetectEvents(d, InGear(3 * TICK, 3)).gearShift);
  CHECK_FALSE(RumbleDetectEvents(d, InGear(4 * TICK, 3)).gearShift);
}

TEST_CASE("shifting into and out of neutral and reverse knocks") {
  RumbleDetectorState d;
  RumbleDetectEvents(d, InGear(0.0, 2));                     // first
  CHECK(RumbleDetectEvents(d, InGear(TICK, 1)).gearShift);      // neutral
  CHECK(RumbleDetectEvents(d, InGear(2 * TICK, 0)).gearShift);  // reverse
  CHECK(RumbleDetectEvents(d, InGear(3 * TICK, 2)).gearShift);  // first
}

TEST_CASE("the first tick, a tick after a pause and a tick after a long gap never knock") {
  RumbleDetectorState d;
  CHECK_FALSE(RumbleDetectEvents(d, InGear(0.0, 3)).gearShift);
  RumbleDetectEvents(d, InGear(TICK, 3, kRumblePaused));
  CHECK_FALSE(RumbleDetectEvents(d, InGear(2 * TICK, 4)).gearShift);
  CHECK_FALSE(RumbleDetectEvents(d, InGear(2 * TICK + 0.5, 5)).gearShift);
}

TEST_CASE("a gear value outside the HUD table neither knocks nor breaks the next edge") {
  RumbleDetectorState d;
  RumbleDetectEvents(d, InGear(0.0, 3));
  CHECK_FALSE(RumbleDetectEvents(d, InGear(TICK, -1)).gearShift);
  CHECK_FALSE(RumbleDetectEvents(d, InGear(2 * TICK, 3)).gearShift);
  CHECK(RumbleDetectEvents(d, InGear(3 * TICK, 4)).gearShift);
}

TEST_CASE("a gear picked in the countdown does not knock when the race starts") {
  RumbleDetectorState d;
  RumbleDetectEvents(d, InGear(0.0, 1, kRumbleCountdown));
  RumbleDetectEvents(d, InGear(TICK, 2, kRumbleCountdown));
  CHECK_FALSE(RumbleDetectEvents(d, InGear(2 * TICK, 2)).gearShift);
}

// --- effects ---

namespace {

RumbleCarSnapshot Car(RumbleGameState state = kRumbleDriving) {
  RumbleCarSnapshot car = {};
  car.state             = state;
  car.speed             = 20.0f;
  car.nWheels           = 4;
  for (int i = 0; i < 4; i++) car.onGround[i] = true;
  return car;
}

RumbleEvents Shift() {
  RumbleEvents e = {};
  e.gearShift    = true;
  return e;
}

double Share(int level) { return level / 65535.0; }

RumbleLevels Hold(RumbleEffects& fx, const RumbleCarSnapshot& car, double from, double to, const RumbleSettings& s) {
  RumbleLevels out = {};
  for (double t = from; t <= to + 1e-9; t += TICK) out = fx.Update(car, RumbleEvents(), t, s);
  return out;
}

}  // namespace

TEST_CASE("the GearShift presets knock ever harder from off to max, and every knock dies away") {
  const int    presets[] = {kShiftOff, kShiftLow, kShiftMedium, kShiftStrong, kShiftMax};
  RumbleLevels knock[5];
  for (int i = 0; i < 5; i++) {
    CAPTURE(presets[i]);
    RumbleSettings s;
    s.gearShift = presets[i];
    RumbleEffects fx;
    knock[i]         = fx.Update(Car(), Shift(), 0.0, s);
    RumbleLevels end = Hold(fx, Car(), TICK, 1.0, s);
    CHECK(end.left == 0);
    CHECK(end.right == 0);
  }
  CHECK(knock[0].left == 0);
  CHECK(knock[0].right == 0);
  CHECK(knock[0].rightTrigger == 0);
  for (int i = 1; i < 5; i++) {
    CAPTURE(presets[i]);
    CHECK(knock[i].left >= knock[i - 1].left);
    CHECK(knock[i].right >= knock[i - 1].right);
    CHECK(knock[i].rightTrigger > knock[i - 1].rightTrigger);
  }
  // low and medium leave the heavy motor out; strong and max bring it in, ever harder
  CHECK(knock[2].left == 0);
  CHECK(knock[3].left > 0);
  CHECK(knock[4].left > knock[3].left);
  CHECK(knock[2].right > 0);
}

TEST_CASE("the gear knock is a Car effect") {
  RumbleSettings s;
  RumbleEffects  full;
  RumbleLevels   atFull = full.Update(Car(), Shift(), 0.0, s);
  s.category[kRumbleCar] = 0.5f;
  RumbleEffects fx;
  RumbleLevels  out = fx.Update(Car(), Shift(), 0.0, s);
  REQUIRE(atFull.right > 0);  // the default (medium) knock is on the light motor
  CHECK(Share(out.right) == doctest::Approx(Share(atFull.right) * 0.5).epsilon(0.01));
  s.category[kRumbleCar] = 0.0f;
  RumbleEffects off;
  out = off.Update(Car(), Shift(), 0.0, s);
  CHECK(out.left == 0);
  CHECK(out.right == 0);
}

TEST_CASE("the countdown plays no gear knock, NOS or shift-timing cue, on the motors or the triggers") {
  RumbleSettings    s;
  RumbleEffects     fx;
  RumbleCarSnapshot car = Car(kRumbleCountdown);
  car.speed             = 0.0f;
  car.gas               = 1.0f;
  car.nosEngaged        = true;
  RumbleEvents e        = Shift();
  e.nosEngage           = true;
  e.shiftCue            = kShiftCueMiss;
  RumbleLevels out      = fx.Update(car, e, 0.0, s);
  CHECK(out.left == 0);
  CHECK(out.right == 0);
  CHECK(out.leftTrigger == 0);
  CHECK(out.rightTrigger == 0);
  out = Hold(fx, car, TICK, 1.0, s);
  CHECK(out.left == 0);
  CHECK(out.right == 0);
  CHECK(out.rightTrigger == 0);
}

// --- engine: the shimmer and the redline hint while driving, the engine running on the grid in the countdown ---

namespace {

RumbleCarSnapshot Revving(float rpm, RumbleGameState state = kRumbleDriving) {
  RumbleCarSnapshot car = Car(state);
  car.rpm               = rpm;
  car.maxRpm            = 8000.0f;
  return car;
}

// Intensity and both motor scales turned all the way up, so anything the engine plays clears the motor floors
RumbleSettings Loud() {
  RumbleSettings s;
  s.intensity       = 2.0f;
  s.leftMotorScale  = 2.0f;
  s.rightMotorScale = 2.0f;
  return s;
}

}  // namespace

TEST_CASE("driving, the running engine shimmers faintly on the light motor at idle and mid revs, under the redline hint and the gear knock") {
  RumbleSettings    s;
  RumbleEffects     idle, mid, hint, knock;
  RumbleLevels      atIdle  = idle.Update(Revving(1000.0f), RumbleEvents(), 0.0, s);
  RumbleLevels      atMid   = mid.Update(Revving(5200.0f), RumbleEvents(), 0.0, s);
  RumbleLevels      atHint  = hint.Update(Revving(7400.0f), RumbleEvents(), 0.0, s);
  RumbleLevels      atKnock = knock.Update(Car(), Shift(), 0.0, s);  // medium: a light-motor tick
  CHECK(atIdle.left == 0);
  CHECK(atMid.left == 0);
  CHECK(atIdle.right > 0);
  CHECK(atMid.right > 0);
  CHECK(atIdle.right < atHint.right);
  CHECK(atMid.right < atHint.right);
  CHECK(atIdle.right < atKnock.right);
}

TEST_CASE("a stopped car with the engine running is silent outside the countdown, even turned all the way up") {
  RumbleCarSnapshot car = Revving(1000.0f);
  car.speed             = 0.0f;
  RumbleEffects fx;
  RumbleLevels  out = fx.Update(car, RumbleEvents(), 0.0, Loud());
  CHECK(out.left == 0);
  CHECK(out.right == 0);
  out = Hold(fx, car, TICK, 1.0, Loud());
  CHECK(out.left == 0);
  CHECK(out.right == 0);
}

TEST_CASE("driving off from a stop brings the shimmer in, and stopping again silences it") {
  RumbleSettings    s;
  RumbleCarSnapshot stopped = Revving(1000.0f);
  stopped.speed             = 0.0f;
  RumbleCarSnapshot rolling = Revving(1000.0f);
  rolling.speed             = 2.0f;
  RumbleEffects fx;
  CHECK(fx.Update(stopped, RumbleEvents(), 0.0, s).right == 0);
  CHECK(fx.Update(rolling, RumbleEvents(), TICK, s).right > 0);
  CHECK(fx.Update(stopped, RumbleEvents(), 2 * TICK, s).right == 0);
}

TEST_CASE("the engine shimmer lasts a long drive, through the fatigue fade, and the heavy motor stays still") {
  RumbleSettings s;
  RumbleEffects  fx;
  RumbleLevels   end = Hold(fx, Revving(1000.0f), 0.0, 12.0, s);
  CHECK(end.left == 0);
  CHECK(end.right > 0);
}

TEST_CASE("near the top of the revs the redline hint buzzes the light motor only, at the default settings") {
  RumbleSettings s;
  RumbleEffects  fx;
  RumbleLevels   out = fx.Update(Revving(7400.0f), RumbleEvents(), 0.0, s);
  CHECK(out.left == 0);
  CHECK(out.right > 0);
}

TEST_CASE("the redline hint grows towards the top of the revs and follows them from tick to tick") {
  RumbleSettings s;
  RumbleEffects  fx;
  RumbleLevels   low  = fx.Update(Revving(7000.0f), RumbleEvents(), 0.0, s);
  RumbleLevels   high = fx.Update(Revving(7900.0f), RumbleEvents(), TICK, s);
  RumbleLevels   mid  = fx.Update(Revving(5000.0f), RumbleEvents(), 2 * TICK, s);
  REQUIRE(low.right > 0);
  CHECK(high.right > low.right);
  CHECK(high.left == 0);
  CHECK(mid.right > 0);  // back to the shimmer
  CHECK(mid.right < low.right);
}

TEST_CASE("the redline hint lasts while the revs stay up, through the fatigue fade") {
  RumbleSettings s;
  RumbleEffects  fx;
  RumbleLevels   start = fx.Update(Revving(6850.0f), RumbleEvents(), 0.0, s);  // just into the hint
  REQUIRE(start.right > 0);
  RumbleLevels end = Hold(fx, Revving(6850.0f), TICK, 12.0, s);
  CHECK(end.right > 0);
  CHECK(end.left == 0);
}

TEST_CASE("a stopped car revving to the redline outside the countdown is silent, even turned all the way up") {
  RumbleCarSnapshot car = Revving(7900.0f);
  car.speed             = 0.0f;
  RumbleEffects fx;
  RumbleLevels  out = fx.Update(car, RumbleEvents(), 0.0, Loud());
  CHECK(out.left == 0);
  CHECK(out.right == 0);
  out = Hold(fx, car, TICK, 1.0, Loud());
  CHECK(out.left == 0);
  CHECK(out.right == 0);
}

TEST_CASE("no redline hint in a drag race, only the shimmer, even turned all the way up") {
  RumbleCarSnapshot idling = Revving(1000.0f);
  idling.dragRace          = true;
  RumbleCarSnapshot car    = Revving(7900.0f);
  car.dragRace             = true;
  RumbleEffects calm, fx;
  RumbleLevels  shimmer = calm.Update(idling, RumbleEvents(), 0.0, Loud());
  RumbleLevels  out     = fx.Update(car, RumbleEvents(), 0.0, Loud());
  REQUIRE(shimmer.right > 0);
  CHECK(out.left == 0);
  CHECK(out.right == shimmer.right);
}

TEST_CASE("after a long cruise the redline hint is as strong as on a fresh start") {
  RumbleSettings s;
  RumbleEffects  fresh, cruised;
  RumbleLevels   hint = fresh.Update(Revving(7400.0f), RumbleEvents(), 0.0, s);
  Hold(cruised, Revving(3000.0f), 0.0, 12.0, s);
  RumbleLevels out = cruised.Update(Revving(7400.0f), RumbleEvents(), 12.0 + TICK, s);
  CHECK(out.right == hint.right);
  CHECK(out.left == 0);
}

TEST_CASE("the redline hint is scaled by the Car setting") {
  RumbleSettings s;
  s.category[kRumbleCar] = 0.0f;
  RumbleEffects fx;
  RumbleLevels  out = fx.Update(Revving(7900.0f), RumbleEvents(), 0.0, s);
  CHECK(out.right == 0);
}

TEST_CASE("no engine without a running engine or a known rev range") {
  RumbleSettings s = Loud();
  RumbleEffects  stalled;
  RumbleLevels   out = stalled.Update(Revving(0.0f, kRumbleCountdown), RumbleEvents(), 0.0, s);
  CHECK(out.left == 0);
  CHECK(out.right == 0);
  RumbleCarSnapshot unknown = Revving(7900.0f);
  unknown.maxRpm            = 0.0f;
  RumbleEffects fx;
  out = fx.Update(unknown, RumbleEvents(), 0.0, s);
  CHECK(out.left == 0);
  CHECK(out.right == 0);
}

TEST_CASE("the countdown plays the engine at the default settings, drag races included") {
  RumbleSettings    s;
  RumbleEffects     grid, drag;
  RumbleCarSnapshot car = Revving(1000.0f, kRumbleCountdown);
  RumbleLevels      hum = grid.Update(car, RumbleEvents(), 0.0, s);
  CHECK((hum.left > 0 || hum.right > 0));
  car.dragRace         = true;
  RumbleLevels dragHum = drag.Update(car, RumbleEvents(), 0.0, s);
  CHECK(dragHum.left == hum.left);
  CHECK(dragHum.right == hum.right);
}

TEST_CASE("the engine on the grid lasts the whole countdown, through the fatigue fade") {
  RumbleSettings s;
  RumbleEffects  fx;
  RumbleLevels   end = Hold(fx, Revving(1000.0f, kRumbleCountdown), 0.0, 12.0, s);
  CHECK(end.right > 0);
}

TEST_CASE("the engine on the grid grows when revving, but nothing else of the car plays") {
  RumbleSettings    s;
  RumbleEffects     idle, revving;
  RumbleLevels      hum = idle.Update(Revving(1000.0f, kRumbleCountdown), RumbleEvents(), 0.0, s);
  RumbleCarSnapshot car = Revving(6000.0f, kRumbleCountdown);
  car.nosEngaged        = true;
  RumbleLevels rev      = revving.Update(car, Shift(), 0.0, s);
  CHECK(rev.left + rev.right > hum.left + hum.right);
  CHECK(rev.leftTrigger == 0);
  CHECK(rev.rightTrigger == 0);
}

// --- throttle feel: the engine grows on the light motor and buzzes the right trigger with the gas, relief on lifting ---

namespace {

RumbleCarSnapshot OnGas(float gas, float rpm = 4000.0f) {
  RumbleCarSnapshot car = Revving(rpm);
  car.gas               = gas;
  return car;
}

}  // namespace

TEST_CASE("on the gas the light motor plays more than the shimmer off the gas, and the heavy motor stays still") {
  RumbleSettings s;
  RumbleEffects  off, on;
  RumbleLevels   lifted  = Hold(off, OnGas(0.0f), 0.0, 0.5, s);
  RumbleLevels   pressed = Hold(on, OnGas(1.0f), 0.0, 0.5, s);
  CHECK(lifted.right > 0);
  CHECK(pressed.right > lifted.right);
  CHECK(lifted.left == 0);
  CHECK(pressed.left == 0);
}

TEST_CASE("full gas plays the light motor more than half gas") {
  RumbleSettings s;
  RumbleEffects  half, full;
  RumbleLevels   atHalf = Hold(half, OnGas(0.5f), 0.0, 0.5, s);
  RumbleLevels   atFull = Hold(full, OnGas(1.0f), 0.0, 0.5, s);
  CHECK(atFull.right > atHalf.right);
}

TEST_CASE("full gas stays under the medium gear knock") {
  RumbleSettings s;
  RumbleEffects  gas, knock;
  RumbleLevels   pressed = Hold(gas, OnGas(1.0f), 0.0, 0.5, s);
  RumbleLevels   atKnock = knock.Update(Car(), Shift(), 0.0, s);
  CHECK(pressed.right < atKnock.right);
}

TEST_CASE("lifting off the gas drops back to the shimmer within 0.2 s") {
  RumbleSettings s;
  RumbleEffects  ref, fx;
  RumbleLevels   shimmer = Hold(ref, OnGas(0.0f), 0.0, 1.0, s);
  RumbleLevels   pressed = Hold(fx, OnGas(1.0f), 0.0, 0.5, s);
  REQUIRE(pressed.right > shimmer.right);
  RumbleLevels lifted = Hold(fx, OnGas(0.0f), 0.5 + TICK, 0.7, s);
  CHECK(lifted.right == shimmer.right);
  CHECK(lifted.left == 0);
}

TEST_CASE("pressing the gas swells in rather than clicking on") {
  RumbleSettings s;
  RumbleEffects  fx, settled;
  Hold(fx, OnGas(0.0f), 0.0, 0.5, s);
  RumbleLevels first = fx.Update(OnGas(1.0f), RumbleEvents(), 0.5 + TICK, s);
  RumbleLevels full  = Hold(settled, OnGas(1.0f), 0.0, 0.5, s);
  CHECK(first.right < full.right);
}

TEST_CASE("a stopped car on the gas is silent on the motors, even turned all the way up") {
  RumbleCarSnapshot car = OnGas(1.0f);
  car.speed             = 0.0f;
  RumbleEffects fx;
  RumbleLevels  out = Hold(fx, car, 0.0, 1.0, Loud());
  CHECK(out.left == 0);
  CHECK(out.right == 0);
}

TEST_CASE("the gas buzzes the right trigger faintly while moving, nothing off the gas") {
  RumbleSettings s;
  RumbleEffects  off, on;
  RumbleLevels   lifted  = off.Update(OnGas(0.0f), RumbleEvents(), 0.0, s);
  RumbleLevels   pressed = on.Update(OnGas(1.0f), RumbleEvents(), 0.0, s);
  CHECK(lifted.rightTrigger == 0);
  CHECK(pressed.rightTrigger > 0);
  CHECK(pressed.leftTrigger == 0);
}

TEST_CASE("the throttle buzz on the right trigger follows the pedal and stays under the gear knock") {
  RumbleSettings s;
  RumbleEffects  half, full, knock;
  RumbleLevels   atHalf  = half.Update(OnGas(0.5f), RumbleEvents(), 0.0, s);
  RumbleLevels   atFull  = full.Update(OnGas(1.0f), RumbleEvents(), 0.0, s);
  RumbleLevels   atKnock = knock.Update(Car(), Shift(), 0.0, s);
  CHECK(atFull.rightTrigger > atHalf.rightTrigger);
  CHECK(atFull.rightTrigger < atKnock.rightTrigger);
}

TEST_CASE("the throttle buzz is a Car effect and silent in a stopped car") {
  RumbleSettings s;
  s.category[kRumbleCar] = 0.0f;
  RumbleEffects muted;
  CHECK(muted.Update(OnGas(1.0f), RumbleEvents(), 0.0, s).rightTrigger == 0);
  RumbleSettings    d;
  RumbleCarSnapshot car = OnGas(1.0f);
  car.speed             = 0.0f;
  RumbleEffects stopped;
  CHECK(stopped.Update(car, RumbleEvents(), 0.0, d).rightTrigger == 0);
}

TEST_CASE("a long full-throttle run keeps both the light motor and the right trigger felt, the heavy motor still") {
  RumbleSettings s;
  RumbleEffects  fx;
  RumbleLevels   end = Hold(fx, OnGas(1.0f), 0.0, 12.0, s);
  CHECK(end.left == 0);
  CHECK(end.right >= RumbleTestMotorFloor(1));
  CHECK(end.rightTrigger > 0);
}

TEST_CASE("the snapshot carries the gauge's full-scale RPM") {
  RumbleUG2Car car = {};
  car.rpm          = 4000.0f;
  car.maxRpm       = 8500.0f;
  RumbleCarSnapshot s = RumbleMakeCarSnapshot(kRumbleDriving, car);
  CHECK(s.rpm == doctest::Approx(4000.0f));
  CHECK(s.maxRpm == doctest::Approx(8500.0f));
}

TEST_CASE("the snapshot carries the game's drag-race flag") {
  RumbleUG2Car car = {};
  CHECK_FALSE(RumbleMakeCarSnapshot(kRumbleDriving, car).dragRace);
  car.dragRace = true;
  CHECK(RumbleMakeCarSnapshot(kRumbleDriving, car).dragRace);
}
