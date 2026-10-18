// Host-side tests for the rumble core. They drive it only through its public interface:
// car snapshots, detected events, time and settings in; motor and trigger levels out.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include "RumbleCore.h"

// MW fork data/Config-MW/NFS_XtendedInput.ini [Rumble] (b5aa64c)
TEST_CASE("default settings are the MW shipped defaults") {
  RumbleSettings s;
  CHECK(s.enabled == true);
  CHECK(s.intensity == 1.0f);
  CHECK(s.leftMotorScale == 1.0f);
  CHECK(s.rightMotorScale == 1.0f);
  CHECK(s.swapMotors == false);
  CHECK(s.category[kRumbleImpacts] == 1.0f);
  CHECK(s.category[kRumbleSurface] == 1.0f);
  CHECK(s.category[kRumbleTyres] == 1.0f);
  CHECK(s.category[kRumbleCar] == 1.0f);
  CHECK(s.gearShift == 2);
  CHECK(s.gearShift == kShiftMedium);
  CHECK(s.impulseTriggers == 2);
  CHECK(s.impulseTriggers == kTriggersAuto);
  CHECK(s.triggerIntensity == 1.0f);
  CHECK(s.triggerPedalScaling == true);
  CHECK(s.telemetry == false);
}

namespace {

const double TICK = 1.0 / 60.0;

RumbleCarSnapshot Driving(float speed = 20.0f) {
  RumbleCarSnapshot car = {};
  car.state             = kRumbleDriving;
  car.speed             = speed;
  car.nWheels           = 4;
  for (int i = 0; i < 4; i++) car.onGround[i] = true;
  return car;
}

RumbleEvents NoEvents() { return RumbleEvents(); }

RumbleEvents Hit(float strength) {
  RumbleEvents e = {};
  e.impact       = strength;
  return e;
}

// 0-65535 motor value as a 0-1 share
double Share(int level) { return level / 65535.0; }

// plays the same snapshot with no events from `from` to `to` and returns the last levels
RumbleLevels Hold(RumbleEffects& fx, const RumbleCarSnapshot& car, double from, double to, const RumbleSettings& s) {
  RumbleLevels out = {};
  for (double t = from; t <= to + 1e-9; t += TICK) out = fx.Update(car, NoEvents(), t, s);
  return out;
}

}  // namespace

TEST_CASE("a hard hit kicks both motors and has died away well before the old 1.2 s heavy tail") {
  RumbleSettings s;
  RumbleEffects  fx;
  RumbleLevels   out = fx.Update(Driving(), Hit(1.0f), 0.0, s);
  CHECK(Share(out.left) == doctest::Approx(1.0).epsilon(0.001));
  CHECK(Share(out.right) == doctest::Approx(1.0).epsilon(0.001));

  out = Hold(fx, Driving(), TICK, 0.8, s);
  CHECK(out.left == 0);
  CHECK(out.right == 0);
}

TEST_CASE("a light hit only plays the light motor") {
  RumbleSettings s;
  RumbleEffects  fx;
  RumbleLevels   out = fx.Update(Driving(), Hit(0.3f), 0.0, s);
  CHECK(out.left == 0);
  CHECK(Share(out.right) == doctest::Approx(0.3).epsilon(0.001));
}

TEST_CASE("no events and no textures give silence") {
  RumbleSettings s;
  RumbleEffects  fx;
  RumbleLevels   out = Hold(fx, Driving(), 0.0, 1.0, s);
  CHECK(out.left == 0);
  CHECK(out.right == 0);
  CHECK(out.leftTrigger == 0);
  CHECK(out.rightTrigger == 0);
}

// --- settings ---

TEST_CASE("overall intensity scales both motors") {
  RumbleSettings s;
  s.intensity        = 0.5f;
  RumbleEffects fx;
  RumbleLevels  out = fx.Update(Driving(), Hit(1.0f), 0.0, s);
  CHECK(Share(out.left) == doctest::Approx(0.5).epsilon(0.001));
  CHECK(Share(out.right) == doctest::Approx(0.5).epsilon(0.001));
}

TEST_CASE("motor scales apply per motor") {
  RumbleSettings s;
  s.leftMotorScale   = 0.5f;
  RumbleEffects fx;
  RumbleLevels  out = fx.Update(Driving(), Hit(1.0f), 0.0, s);
  CHECK(Share(out.left) == doctest::Approx(0.5).epsilon(0.001));
  CHECK(Share(out.right) == doctest::Approx(1.0).epsilon(0.001));
}

TEST_CASE("category strength scales only its own effects") {
  RumbleSettings s;
  s.category[kRumbleImpacts] = 2.0f;
  s.category[kRumbleSurface] = 0.0f;
  RumbleEffects fx;
  RumbleLevels  out = fx.Update(Driving(), Hit(0.3f), 0.0, s);
  CHECK(Share(out.right) == doctest::Approx(0.6).epsilon(0.001));

  RumbleEffects bumps;
  RumbleEvents  e = {};
  e.bump          = true;
  out             = bumps.Update(Driving(), e, 0.0, s);
  CHECK(out.left == 0);
  CHECK(out.right == 0);
}

TEST_CASE("an impacts strength of 0 silences hits") {
  RumbleSettings s;
  s.category[kRumbleImpacts] = 0.0f;
  RumbleEffects fx;
  RumbleLevels  out = fx.Update(Driving(), Hit(1.0f), 0.0, s);
  CHECK(out.left == 0);
  CHECK(out.right == 0);
}

TEST_CASE("swap motors exchanges heavy and light") {
  RumbleSettings s;
  s.swapMotors       = true;
  RumbleEffects fx;
  RumbleLevels  out = fx.Update(Driving(), Hit(0.3f), 0.0, s);
  CHECK(Share(out.left) == doctest::Approx(0.3).epsilon(0.001));
  CHECK(out.right == 0);
}

TEST_CASE("disabled gives silence") {
  RumbleSettings s;
  s.enabled          = false;
  RumbleEffects fx;
  RumbleLevels  out = fx.Update(Driving(), Hit(1.0f), 0.0, s);
  CHECK(out.left == 0);
  CHECK(out.right == 0);
}

// --- game state ---

TEST_CASE("paused, replay and menus are silent") {
  RumbleGameState silent[] = {kRumblePaused, kRumbleReplay, kRumbleMenus};
  for (RumbleGameState state : silent) {
    CAPTURE(state);
    RumbleSettings    s;
    RumbleEffects     fx;
    RumbleCarSnapshot car = Driving();
    car.state             = state;
    car.nosEngaged        = true;
    RumbleLevels out      = fx.Update(car, Hit(1.0f), 0.0, s);
    CHECK(out.left == 0);
    CHECK(out.right == 0);
    CHECK(out.rightTrigger == 0);
  }
}

TEST_CASE("pausing stops a hit that is playing, and it does not come back on resume") {
  RumbleSettings    s;
  RumbleEffects     fx;
  fx.Update(Driving(), Hit(1.0f), 0.0, s);
  RumbleCarSnapshot paused = Driving();
  paused.state             = kRumblePaused;
  RumbleLevels out         = fx.Update(paused, NoEvents(), TICK, s);
  CHECK(out.left == 0);
  out = fx.Update(Driving(), NoEvents(), 2 * TICK, s);
  CHECK(out.left == 0);
  CHECK(out.right == 0);
}

TEST_CASE("the countdown ignores hits and bumps") {
  RumbleSettings    s;
  RumbleEffects     fx;
  RumbleCarSnapshot car = Driving(0.0f);
  car.state             = kRumbleCountdown;
  RumbleEvents e        = Hit(1.0f);
  e.bump                = true;
  e.landing             = 1.0f;
  RumbleLevels out      = fx.Update(car, e, 0.0, s);
  CHECK(out.left == 0);
  CHECK(out.right == 0);
}

// --- mixing ---

TEST_CASE("an impact ducks the textures") {
  RumbleSettings    s;
  RumbleEffects     fx;
  RumbleCarSnapshot car = Driving();
  car.nosEngaged        = true;  // the NOS sustain texture, light motor
  RumbleLevels plain    = fx.Update(car, NoEvents(), 0.0, s);
  REQUIRE(plain.right > 0);

  // a light hit, weaker than the sustain: unducked, the sustain would still be the strongest
  RumbleLevels ducked = fx.Update(car, Hit(0.1f), TICK, s);
  CHECK(ducked.right > 0);
  CHECK(ducked.right < plain.right);

  RumbleLevels after = Hold(fx, car, 2 * TICK, 1.0, s);  // the hit is over
  CHECK(after.right == plain.right);
}

TEST_CASE("a long texture fades but never to nothing, and recovers after a quiet spell") {
  RumbleSettings    s;
  RumbleEffects     fx;
  RumbleCarSnapshot car   = Driving();
  car.nosEngaged          = true;
  RumbleLevels      fresh = fx.Update(car, NoEvents(), 0.0, s);
  REQUIRE(fresh.right > 0);
  RumbleLevels faded = Hold(fx, car, TICK, 10.0, s);
  CHECK(faded.right < fresh.right);
  CHECK(faded.right > 0);

  RumbleCarSnapshot quiet = Driving();
  Hold(fx, quiet, 10.0 + TICK, 15.0, s);
  RumbleLevels back = fx.Update(car, NoEvents(), 15.0 + TICK, s);
  CHECK(back.right == fresh.right);
}

TEST_CASE("pulses don't fade") {
  RumbleSettings    s;
  RumbleEffects     fx;
  RumbleCarSnapshot car = Driving();
  car.nosEngaged        = true;
  s.gearShift           = kShiftStrong;  // a gear knock with a heavy share
  Hold(fx, car, 0.0, 9.0, s);
  RumbleEvents e = {};
  e.gearShift    = true;
  RumbleEffects fresh;
  RumbleLevels  knock = fresh.Update(Driving(), e, 0.0, s);
  REQUIRE(knock.left > 0);
  RumbleLevels out = fx.Update(car, e, 9.0 + TICK, s);
  CHECK(out.left == knock.left);
}

// --- motor floor: a motor is either off or clearly felt ---

namespace {

// 0 or at or above that motor's floor (to the pad's 1/65535 resolution)
bool OffOrAboveFloor(int level, int motor) { return level == 0 || Share(level) >= RUMBLE_MOTOR_FLOOR[motor] - 1.0 / 65535.0; }

RumbleCarSnapshot LockedUp(float brake) {
  RumbleCarSnapshot car = Driving();
  car.brake             = brake;
  for (int i = 0; i < 4; i++) car.slip[i] = -15.0f;
  return car;
}

RumbleEvents Bump(float strength) {
  RumbleEvents e = {};
  e.bump         = true;
  e.bumpStrength = strength;
  return e;
}

}  // namespace

TEST_CASE("every non-zero motor level is at or above that motor's floor") {
  struct Scenario {
    const char*       name;
    RumbleCarSnapshot car;
    RumbleEvents      first;  // events on the first tick only
  };
  RumbleCarSnapshot nos = Driving();
  nos.nosEngaged        = true;
  RumbleEvents shift    = {};
  shift.gearShift       = true;
  Scenario scenarios[]  = {
      {"hard hit", Driving(), Hit(1.0f)}, {"light hit", Driving(), Hit(0.3f)},     {"hard bump", Driving(), Bump(1.0f)},
      {"soft bump", Driving(), Bump(0.0f)}, {"nos", nos, NoEvents()},              {"shift", Driving(), shift},
      {"lockup", LockedUp(1.0f), NoEvents()}, {"half lockup", LockedUp(0.5f), NoEvents()},
  };
  for (const Scenario& sc : scenarios) {
    for (int step = 1; step <= 20; step++) {
      RumbleSettings s;
      s.intensity = step * 0.05f;
      CAPTURE(sc.name);
      CAPTURE(s.intensity);
      RumbleEffects fx;
      RumbleLevels  out = fx.Update(sc.car, sc.first, 0.0, s);
      CHECK(OffOrAboveFloor(out.left, 0));
      CHECK(OffOrAboveFloor(out.right, 1));
      for (double t = TICK; t <= 1.5; t += TICK) {
        out = fx.Update(sc.car, NoEvents(), t, s);
        CHECK(OffOrAboveFloor(out.left, 0));
        CHECK(OffOrAboveFloor(out.right, 1));
      }
    }
  }
}

TEST_CASE("lowering intensity makes a weak effect drop out instead of going under the floor") {
  RumbleSettings s;
  s.intensity = 0.5f;
  RumbleEffects half;
  RumbleLevels  out = half.Update(Driving(), Hit(0.3f), 0.0, s);  // a light hit: light motor only
  REQUIRE(out.right > 0);

  s.intensity = 0.2f;
  RumbleEffects low;
  out = low.Update(Driving(), Hit(0.3f), 0.0, s);
  CHECK(out.right == 0);
  CHECK(out.left == 0);
}

TEST_CASE("a fading hit cuts to nothing once it passes under the floor, and stays off") {
  RumbleSettings s;
  RumbleEffects  fx;
  RumbleLevels   out = fx.Update(Driving(), Hit(0.3f), 0.0, s);
  REQUIRE(out.right > 0);
  bool off = false;
  for (double t = TICK; t <= 0.5; t += TICK) {
    out = fx.Update(Driving(), NoEvents(), t, s);
    CAPTURE(t);
    CHECK(OffOrAboveFloor(out.right, 1));
    if (off) CHECK(out.right == 0);
    if (out.right == 0) off = true;
  }
  CHECK(off);  // the rattle's tail runs to 0.55 s, the floor ends it well before 0.5 s
}

TEST_CASE("the floor belongs to the physical motor, also with swap motors") {
  // a light hit at 0.15: above the light motor's floor, under the heavy motor's
  REQUIRE(0.15 >= RUMBLE_MOTOR_FLOOR[1]);
  REQUIRE(0.15 < RUMBLE_MOTOR_FLOOR[0]);
  RumbleSettings s;
  RumbleEffects  plain;
  RumbleLevels   out = plain.Update(Driving(), Hit(0.15f), 0.0, s);
  CHECK(out.right > 0);

  s.swapMotors = true;
  RumbleEffects swapped;
  out = swapped.Update(Driving(), Hit(0.15f), 0.0, s);
  CHECK(out.left == 0);  // the light effect lands on the heavy motor, where it is under the floor
  CHECK(out.right == 0);
}

TEST_CASE("the triggers are not floored") {
  RumbleSettings s;
  s.triggerIntensity = 0.05f;
  RumbleEffects fx;
  RumbleLevels  out = fx.Update(LockedUp(1.0f), NoEvents(), 0.0, s);
  CHECK(out.leftTrigger > 0);
  CHECK(Share(out.leftTrigger) < RUMBLE_MOTOR_FLOOR[1]);
}

// --- car effects ---

TEST_CASE("a gear shift knocks with the preset's feel and is over quickly") {
  RumbleEvents e = {};
  e.gearShift    = true;

  RumbleSettings s;  // medium: a crisp light-motor and right-trigger tick, no heavy thud
  RumbleEffects  fx;
  RumbleLevels   out = fx.Update(Driving(), e, 0.0, s);
  CHECK(out.left == 0);
  CHECK(out.right > 0);
  CHECK(Share(out.right) >= RUMBLE_MOTOR_FLOOR[1]);  // felt on pads without trigger motors
  CHECK(out.rightTrigger > 0);
  out = Hold(fx, Driving(), TICK, 0.2, s);
  CHECK(out.left == 0);
  CHECK(out.right == 0);
  CHECK(out.rightTrigger == 0);

  s.gearShift = kShiftLow;  // the trigger only
  RumbleEffects low;
  out = low.Update(Driving(), e, 0.0, s);
  CHECK(out.left == 0);
  CHECK(out.right == 0);
  CHECK(out.rightTrigger > 0);

  s.gearShift = kShiftStrong;  // keeps the heavy knock
  RumbleEffects strong;
  out = strong.Update(Driving(), e, 0.0, s);
  CHECK(out.left > 0);
  CHECK(out.right > 0);
  CHECK(out.rightTrigger > 0);

  s.gearShift        = kShiftOff;
  RumbleEffects off;
  out = off.Update(Driving(), e, 0.0, s);
  CHECK(out.left == 0);
  CHECK(out.right == 0);
  CHECK(out.rightTrigger == 0);

  s.gearShift        = kShiftMax;
  RumbleEffects max;
  out = max.Update(Driving(), e, 0.0, s);
  CHECK(Share(out.left) == doctest::Approx(1.0).epsilon(0.001));
  CHECK(Share(out.right) == doctest::Approx(1.0).epsilon(0.001));
}

TEST_CASE("the shift-timing cue plays only on Perfect or Miss") {
  RumbleSettings s;
  RumbleEvents   e = {};

  RumbleEffects none;
  RumbleLevels  out = none.Update(Driving(), e, 0.0, s);
  CHECK(out.left == 0);
  CHECK(out.right == 0);

  e.shiftCue = kShiftCuePerfect;
  RumbleEffects perfect;
  out = perfect.Update(Driving(), e, 0.0, s);
  CHECK(out.left == 0);
  CHECK(Share(out.right) == doctest::Approx(0.4).epsilon(0.001));
  CHECK(Share(out.rightTrigger) == doctest::Approx(0.35).epsilon(0.001));

  e.shiftCue = kShiftCueMiss;
  RumbleEffects miss;
  out = miss.Update(Driving(), e, 0.0, s);
  CHECK(Share(out.left) == doctest::Approx(0.35).epsilon(0.001));
  CHECK(Share(out.right) == doctest::Approx(0.5).epsilon(0.001));
  CHECK(Share(out.rightTrigger) == doctest::Approx(0.25).epsilon(0.001));
}

TEST_CASE("NOS engaging kicks, then a light-motor sustain while it burns, then nothing") {
  RumbleSettings    s;
  RumbleEffects     fx;
  RumbleCarSnapshot car = Driving();
  car.nosEngaged        = true;
  RumbleEvents e        = {};
  e.nosEngage           = true;
  RumbleLevels out      = fx.Update(car, e, 0.0, s);
  CHECK(Share(out.left) == doctest::Approx(1.0).epsilon(0.001));
  CHECK(Share(out.right) == doctest::Approx(0.3).epsilon(0.001));

  out = Hold(fx, car, TICK, 0.7, s);
  CHECK(out.left == 0);  // the sustain has no heavy share
  CHECK(Share(out.right) == doctest::Approx(0.30).epsilon(0.001));

  out = Hold(fx, Driving(), 0.7 + TICK, 0.8, s);
  CHECK(out.left == 0);
  CHECK(out.right == 0);
}

// --- surface ---

TEST_CASE("a bump knocks the light motor once, harder for a harder bump, and only a hard one adds the heavy motor") {
  RumbleSettings s;
  RumbleEvents   e = {};
  e.bump           = true;

  RumbleEffects soft;
  RumbleLevels  softKnock = soft.Update(Driving(), e, 0.0, s);
  CHECK(softKnock.left == 0);
  CHECK(softKnock.right > 0);
  RumbleLevels out = Hold(soft, Driving(), TICK, 0.2, s);
  CHECK(out.left == 0);
  CHECK(out.right == 0);

  e.bumpStrength = 0.2f;  // still a light bump
  RumbleEffects light;
  out = light.Update(Driving(), e, 0.0, s);
  CHECK(out.left == 0);
  CHECK(out.right > softKnock.right);

  e.bumpStrength = 1.0f;
  RumbleEffects hard;
  RumbleLevels  hardKnock = hard.Update(Driving(), e, 0.0, s);
  CHECK(hardKnock.left > 0);
  CHECK(hardKnock.right > softKnock.right);
  out = Hold(hard, Driving(), TICK, 0.2, s);
  CHECK(out.left == 0);
  CHECK(out.right == 0);
}

TEST_CASE("a landing is a Surface effect") {
  RumbleSettings s;
  s.category[kRumbleImpacts] = 0.0f;
  RumbleEvents e             = {};
  e.landing                  = 1.0f;
  RumbleEffects fx;
  RumbleLevels  out = fx.Update(Driving(), e, 0.0, s);
  CHECK(Share(out.left) == doctest::Approx(1.0).epsilon(0.001));
  CHECK(Share(out.right) == doctest::Approx(1.0).epsilon(0.001));
}

// --- tyres and triggers ---

TEST_CASE("full lockup buzzes the light motor, not the heavy one, and pulses the left trigger") {
  RumbleSettings s;
  RumbleEffects  fx;
  RumbleLevels   out = fx.Update(LockedUp(1.0f), NoEvents(), 0.0, s);
  CHECK(out.left == 0);
  CHECK(Share(out.right) == doctest::Approx(0.6).epsilon(0.001));
  CHECK(Share(out.leftTrigger) == doctest::Approx(0.6).epsilon(0.001));
}

// --- continuous textures stay off the heavy motor (ADR 0003) ---

namespace {

// a surface with a strong skid wave on the heavy channel, the way the PS2 data authors it for a single big motor
const RumbleSurfaceWaves kSkidSurface = {{}, 0, {{10.0f, 0.5f, 0.5f, 0.0f, 10.0f, 0.5f, 0.5f, 1.0f}}, 1};

// a launch at 5 m/s, flat out, the rear wheels spinning 15 m/s faster than the road
RumbleCarSnapshot Spinning() {
  RumbleCarSnapshot car = Driving(5.0f);
  car.gas               = 1.0f;
  car.slip[2] = car.slip[3] = 15.0f;
  return car;
}

// a drift at 25 m/s, the rear wheels sliding sideways at 15 m/s
RumbleCarSnapshot Sliding() {
  RumbleCarSnapshot car = Driving(25.0f);
  car.gas               = 0.6f;
  car.skid[2]           = 15.0f;
  car.skid[3]           = -15.0f;
  return car;
}

}  // namespace

TEST_CASE("wheelspin, lockup, slides, scrape and the NOS sustain play on the light motor, never the heavy one") {
  struct Scenario {
    const char*       name;
    RumbleCarSnapshot car;
    float             scrapeSpeed;  // on every tick
  };
  RumbleCarSnapshot nos = Driving();
  nos.nosEngaged        = true;
  Scenario scenarios[]  = {
      {"wheelspin", Spinning(), 0.0f}, {"lockup", LockedUp(1.0f), 0.0f}, {"slide", Sliding(), 0.0f},
      {"scrape", Driving(), 12.0f},    {"nos sustain", nos, 0.0f},
  };
  RumbleSettings plain;
  RumbleSettings loud;  // everything as far up as the ini goes, so no heavy share can hide under the floor
  loud.intensity      = 2.0f;
  loud.leftMotorScale = 2.0f;
  for (int i = 0; i < kRumbleCategoryCount; i++) loud.category[i] = 2.0f;
  const RumbleSettings* settings[] = {&plain, &loud};

  for (const Scenario& sc : scenarios) {
    for (const RumbleSettings* s : settings) {
      CAPTURE(sc.name);
      CAPTURE(s->intensity);
      RumbleEffects fx;
      fx.SetSurfaceTable(&kSkidSurface, 1);
      RumbleEvents e  = {};
      e.scrapeSpeed   = sc.scrapeSpeed;
      int heavyPeak   = 0;
      int lightLowest = 65535;
      for (double t = 0.0; t <= 1.0; t += TICK) {
        RumbleLevels out = fx.Update(sc.car, e, t, *s);
        if (out.left > heavyPeak) heavyPeak = out.left;
        if (t > 0.1 && out.right < lightLowest) lightLowest = out.right;
      }
      CHECK(heavyPeak == 0);
      CHECK(Share(lightLowest) >= RUMBLE_MOTOR_FLOOR[1]);  // felt all the way through, not flickering at the floor
    }
  }
}

TEST_CASE("trigger intensity and pedal scaling shape the triggers") {
  RumbleSettings s;
  s.triggerIntensity = 0.5f;
  RumbleEffects fx;
  RumbleLevels  out = fx.Update(LockedUp(1.0f), NoEvents(), 0.0, s);
  CHECK(Share(out.leftTrigger) == doctest::Approx(0.3).epsilon(0.001));

  RumbleSettings scaled;
  RumbleEffects  half;
  out = half.Update(LockedUp(0.5f), NoEvents(), 0.0, scaled);
  CHECK(Share(out.leftTrigger) == doctest::Approx(0.6 * (0.35 + 0.65 * 0.6156)).epsilon(0.002));

  RumbleSettings fixed;
  fixed.triggerPedalScaling = false;
  RumbleEffects flat;
  out = flat.Update(LockedUp(0.5f), NoEvents(), 0.0, fixed);
  CHECK(Share(out.leftTrigger) == doctest::Approx(0.6).epsilon(0.001));
}

// --- output: the device sends levels through a backend (XInput / Windows.Gaming.Input in the game) ---

namespace {

struct FakeBackend : RumbleBackend {
  int  motorCalls = 0;
  int  left[4]    = {-1, -1, -1, -1};  // last values per pad, -1 = never set
  int  right[4]   = {-1, -1, -1, -1};
  bool connected  = true;

  bool   wgiAvailable = true;
  int    wgiPads      = 0;
  bool   steamPad     = false;
  int    queries      = 0;
  int    triggerCalls = 0;
  double wgi[4]       = {-1, -1, -1, -1};  // left, right, left trigger, right trigger

  bool SetMotors(int pad, int l, int r) override {
    motorCalls++;
    if (!connected) return false;
    left[pad]  = l;
    right[pad] = r;
    return true;
  }
  bool QueryTriggerPads(double /*now*/, int& count, bool& steam) override {
    queries++;
    count = wgiPads;
    steam = steamPad;
    return wgiAvailable;
  }
  void SetTriggerPads(double l, double r, double lt, double rt) override {
    triggerCalls++;
    wgi[0] = l;
    wgi[1] = r;
    wgi[2] = lt;
    wgi[3] = rt;
  }
};

RumbleCarSnapshot Nos() {
  RumbleCarSnapshot car = Driving();
  car.nosEngaged        = true;  // steady texture: light 30 %, no heavy share
  return car;
}

RumbleEvents Shift() {
  RumbleEvents e = {};
  e.gearShift    = true;
  return e;
}

}  // namespace

TEST_CASE("motor values are rounded to the pad's 1 % steps") {
  CHECK(RumbleRoundToPercent(0) == 0);
  CHECK(RumbleRoundToPercent(65535) == 65535);
  CHECK(RumbleRoundToPercent(1000) == 1310);   // 1.5 % -> 2 %
  CHECK(RumbleRoundToPercent(32767) == 32767);  // 50 %
  CHECK(RumbleRoundToPercent(32900) == 32767);
}

TEST_CASE("a steady level is sent once, and a slow fade costs one call per 1 % step") {
  RumbleSettings s;
  FakeBackend    pad;
  RumbleDevice   dev(pad);
  for (double t = 0.0; t <= 1.0; t += TICK) dev.Tick(Nos(), NoEvents(), t, s, 0);
  CHECK(pad.motorCalls == 1);
  CHECK(pad.left[0] == 0);
  CHECK(pad.right[0] == RumbleRoundToPercent((int)(0.30f * 65535.0f)));

  // fatigue takes light 30 -> 18 %: at most 12 changes over 300 ticks
  for (double t = 1.0 + TICK; t <= 9.0; t += TICK) dev.Tick(Nos(), NoEvents(), t, s, 0);
  CHECK(pad.motorCalls <= 1 + 12);
  CHECK(pad.motorCalls > 5);
}

TEST_CASE("pausing sends zero once") {
  RumbleSettings s;
  FakeBackend    pad;
  RumbleDevice   dev(pad);
  dev.Tick(Nos(), NoEvents(), 0.0, s, 0);
  RumbleCarSnapshot paused = Nos();
  paused.state             = kRumblePaused;
  dev.Tick(paused, NoEvents(), TICK, s, 0);
  dev.Tick(paused, NoEvents(), 2 * TICK, s, 0);
  CHECK(pad.motorCalls == 2);
  CHECK(pad.left[0] == 0);
  CHECK(pad.right[0] == 0);
}

TEST_CASE("rumble goes to the chosen pad, and the pad it leaves is stopped") {
  RumbleSettings s;
  FakeBackend    pads;
  RumbleDevice   dev(pads);
  dev.Tick(Nos(), NoEvents(), 0.0, s, 0);
  CHECK(pads.right[0] > 0);
  dev.Tick(Nos(), NoEvents(), TICK, s, 2);
  CHECK(pads.left[0] == 0);
  CHECK(pads.right[0] == 0);
  CHECK(pads.right[2] > 0);
  CHECK(pads.left[1] == -1);
}

TEST_CASE("a disconnected pad gets its level again once it comes back") {
  RumbleSettings s;
  FakeBackend    pad;
  RumbleDevice   dev(pad);
  pad.connected = false;
  dev.Tick(Nos(), NoEvents(), 0.0, s, 0);
  pad.connected = true;
  dev.Tick(Nos(), NoEvents(), TICK, s, 0);
  CHECK(pad.right[0] > 0);
}

TEST_CASE("auto trigger mode uses trigger rumble only with exactly one real Xbox pad") {
  CHECK(RumbleUseTriggerPads(kTriggersAuto, 1, false) == true);
  CHECK(RumbleUseTriggerPads(kTriggersAuto, 2, false) == false);
  CHECK(RumbleUseTriggerPads(kTriggersAuto, 1, true) == false);  // Steam's virtual pad
  CHECK(RumbleUseTriggerPads(kTriggersAuto, 0, false) == false);
  CHECK(RumbleUseTriggerPads(kTriggersOn, 2, true) == true);
  CHECK(RumbleUseTriggerPads(kTriggersOn, 0, false) == false);
  CHECK(RumbleUseTriggerPads(kTriggersOff, 1, false) == false);
}

TEST_CASE("with one Xbox pad the motors and triggers go through the trigger backend") {
  RumbleSettings s;
  s.gearShift = kShiftStrong;  // a knock on both motors and the right trigger
  FakeBackend pad;
  pad.wgiPads = 1;
  RumbleDevice dev(pad);
  dev.Tick(Driving(), Shift(), 0.0, s, 0);
  CHECK(pad.triggerCalls == 1);
  CHECK(pad.wgi[0] == doctest::Approx(0.9).epsilon(0.01));
  CHECK(pad.wgi[3] == doctest::Approx(0.9).epsilon(0.01));
  CHECK(pad.left[0] <= 0);  // nothing played over XInput
}

TEST_CASE("auto trigger mode falls back to plain rumble with more than one pad") {
  RumbleSettings s;
  s.gearShift = kShiftStrong;
  FakeBackend pads;
  pads.wgiPads = 2;
  RumbleDevice dev(pads);
  dev.Tick(Driving(), Shift(), 0.0, s, 0);
  CHECK(pads.triggerCalls == 0);
  CHECK(Share(pads.left[0]) == doctest::Approx(0.9).epsilon(0.01));
}

TEST_CASE("leaving the trigger backend zeroes it") {
  RumbleSettings s;
  FakeBackend    pads;
  pads.wgiPads = 1;
  RumbleDevice dev(pads);
  dev.Tick(Nos(), NoEvents(), 0.0, s, 0);
  pads.wgiPads = 2;  // a second pad is plugged in
  dev.Tick(Nos(), NoEvents(), TICK, s, 0);
  CHECK(pads.wgi[0] == 0.0);
  CHECK(pads.wgi[1] == 0.0);
  CHECK(pads.right[0] > 0);
}

TEST_CASE("trigger rumble off never touches the trigger backend") {
  RumbleSettings s;
  s.impulseTriggers = kTriggersOff;
  FakeBackend pad;
  pad.wgiPads = 1;
  RumbleDevice dev(pad);
  dev.Tick(Nos(), NoEvents(), 0.0, s, 0);
  CHECK(pad.queries == 0);
  CHECK(pad.triggerCalls == 0);
  CHECK(pad.right[0] > 0);
}

TEST_CASE("the watchdog stops the motors when ticks cease or focus is lost") {
  RumbleSettings s;
  FakeBackend    pad;
  RumbleDevice   dev(pad);
  dev.Tick(Nos(), NoEvents(), 0.0, s, 0);
  dev.Watchdog(0.1, true, s);
  CHECK(pad.right[0] > 0);
  dev.Watchdog(0.3, true, s);
  CHECK(pad.left[0] == 0);
  CHECK(pad.right[0] == 0);

  dev.Tick(Nos(), NoEvents(), 1.0, s, 0);  // ticking again resumes
  CHECK(pad.right[0] > 0);
  dev.Watchdog(1.0, false, s);
  CHECK(pad.right[0] == 0);
}

TEST_CASE("the watchdog stops a hit that was playing") {
  RumbleSettings s;
  FakeBackend    pad;
  RumbleDevice   dev(pad);
  dev.Tick(Driving(), Hit(1.0f), 0.0, s, 0);
  dev.Watchdog(0.5, true, s);
  dev.Tick(Driving(), NoEvents(), 0.6, s, 0);
  CHECK(pad.left[0] == 0);
  CHECK(pad.right[0] == 0);
}

TEST_CASE("stop-all zeroes every pad and the triggers, and the device resends afterwards") {
  RumbleSettings s;
  FakeBackend    pads;
  RumbleDevice   dev(pads);
  dev.Tick(Nos(), NoEvents(), 0.0, s, 0);
  RumbleStopAllPads(pads, s);
  for (int i = 0; i < 4; i++) {
    CHECK(pads.left[i] == 0);
    CHECK(pads.right[i] == 0);
  }
  CHECK(pads.triggerCalls == 1);
  CHECK(pads.wgi[0] == 0.0);

  dev.Tick(Nos(), NoEvents(), TICK, s, 0);
  CHECK(pads.right[0] > 0);
}

TEST_CASE("stop-all from DLL detach skips the trigger backend, and does nothing when disabled") {
  RumbleSettings s;
  FakeBackend    pads;
  RumbleStopAllPads(pads, s, true);
  CHECK(pads.motorCalls == 4);
  CHECK(pads.triggerCalls == 0);

  s.enabled = false;
  FakeBackend untouched;
  RumbleStopAllPads(untouched, s);
  CHECK(untouched.motorCalls == 0);
}
