// Host-side tests for the tyre effects (ticket 10): the raw per-wheel contact, slip and skid the reader takes from the
// car, through the car snapshot and the core's tyre mixing, to the pad. Wheelspin, lockup and slide must each rise with
// slip, fall when the tyres grip again, follow the Tyres setting, and stay silent while the tyres grip.
#include <cstdlib>

#include "doctest.h"

#include "RumblePlayer.h"

namespace {

const double TICK = 1.0 / 60.0;

struct TyrePads : RumbleBackend {
  int left  = 0;
  int right = 0;

  bool SetMotors(int pad, int l, int r) override {
    if (pad == 0) {
      left  = l;
      right = r;
    }
    return true;
  }
  bool QueryTriggerPads(double, int&, bool&) override { return false; }
  void SetTriggerPads(double, double, double, double) override {}

  int Strongest() const { return left > right ? left : right; }
};

// a live race tick at a steady speed, all four wheels on the road and gripping
RumbleUG2Sample Rolling(double time, float speed) {
  RumbleUG2Sample s    = {};
  s.time               = time;
  s.globals.flowManager  = 6;
  s.globals.hasGameFlow  = true;
  s.globals.gameFlow     = 4;
  s.globals.hasReplay    = true;
  s.globals.hasRaceStage = true;
  s.globals.raceStage    = 4;
  s.state              = RumbleClassifyGameState(s.globals);
  s.carRead            = true;
  s.car.driverType     = 1;
  s.car.velocity[0]    = speed;
  s.car.speed          = speed;
  s.car.gear           = 3;
  for (int i = 0; i < 4; i++) s.car.ground[i] = 1;
  return s;
}

// a launch: full throttle, the rear (driven) wheels spinning `slip` m/s faster than the road
RumbleUG2Sample Launch(double time, float slip) {
  RumbleUG2Sample s = Rolling(time, 5.0f);
  s.car.gas         = 1.0f;
  s.car.slip[2] = s.car.slip[3] = slip;
  return s;
}

// a panic stop: full brake at 30 m/s, every wheel dragging `slip` m/s slower than the road
RumbleUG2Sample PanicStop(double time, float slip) {
  RumbleUG2Sample s = Rolling(time, 30.0f);
  s.car.brake       = 1.0f;
  for (int i = 0; i < 4; i++) s.car.slip[i] = -slip;
  return s;
}

// a drift: the rear wheels sliding sideways at `skid` m/s
RumbleUG2Sample Drift(double time, float skid) {
  RumbleUG2Sample s = Rolling(time, 25.0f);
  s.car.gas         = 0.6f;
  s.car.skid[2]     = skid;
  s.car.skid[3]     = -skid;
  return s;
}

typedef RumbleUG2Sample (*Scenario)(double, float);

// plays `scenario` at `amount` for a quarter second from `from` and returns the strongest motor at the end
int Play(RumblePlayer& player, TyrePads& pads, const RumbleSettings& s, Scenario scenario, float amount, double from) {
  for (double t = from; t < from + 0.25; t += TICK) player.Tick(scenario(t, amount), true, s, 0);
  return pads.Strongest();
}

}  // namespace

TEST_CASE("a hard launch with the rear wheels spinning rumbles, harder the more they spin") {
  RumbleSettings s;
  TyrePads       pads;
  RumblePlayer   player(pads);
  int            light = Play(player, pads, s, Launch, 6.0f, 0.0);
  int            hard  = Play(player, pads, s, Launch, 18.0f, 0.25);
  CHECK(light > 0);
  CHECK(hard > light);
}

TEST_CASE("the wheelspin dies away once the tyres hook up") {
  RumbleSettings s;
  TyrePads       pads;
  RumblePlayer   player(pads);
  CHECK(Play(player, pads, s, Launch, 18.0f, 0.0) > 0);
  CHECK(Play(player, pads, s, Launch, 0.0f, 0.25) == 0);
}

TEST_CASE("locking the wheels in a panic stop rumbles, harder the more they drag, and stops when they roll again") {
  RumbleSettings s;
  TyrePads       pads;
  RumblePlayer   player(pads);
  int            light = Play(player, pads, s, PanicStop, 5.0f, 0.0);
  int            hard  = Play(player, pads, s, PanicStop, 15.0f, 0.25);
  CHECK(light > 0);
  CHECK(hard > light);
  CHECK(Play(player, pads, s, PanicStop, 0.0f, 0.5) == 0);
}

TEST_CASE("a slide builds with the sideways speed of the rear tyres and fades when the car straightens") {
  RumbleSettings s;
  TyrePads       pads;
  RumblePlayer   player(pads);
  int            light = Play(player, pads, s, Drift, 8.0f, 0.0);  // a gentle slide, still above the light motor's floor
  int            hard  = Play(player, pads, s, Drift, 15.0f, 0.25);
  CHECK(light > 0);
  CHECK(hard > light);
  CHECK(Play(player, pads, s, Drift, 0.0f, 0.5) == 0);
}

TEST_CASE("gripping tyres are silent, even with the pedals down and a little slip") {
  // a tyre at its best grip still slips a little: hard acceleration, threshold braking, a fast clean corner
  Scenario scenarios[] = {Launch, PanicStop, Drift};
  for (Scenario scenario : scenarios) {
    RumbleSettings s;
    TyrePads       pads;
    RumblePlayer   player(pads);
    CHECK(Play(player, pads, s, scenario, 1.0f, 0.0) == 0);
  }
}

TEST_CASE("the Tyres setting scales every tyre texture, and 0 turns them off") {
  Scenario scenarios[] = {Launch, PanicStop, Drift};
  for (Scenario scenario : scenarios) {
    RumbleSettings full;
    RumbleSettings half;
    RumbleSettings off;
    half.category[kRumbleTyres] = 0.5f;
    off.category[kRumbleTyres]  = 0.0f;
    TyrePads     a, b, c;
    RumblePlayer fullPlayer(a), halfPlayer(b), offPlayer(c);
    // flat out, so that half of it is still above the motor floor
    int          fullLevel = Play(fullPlayer, a, full, scenario, 18.0f, 0.0);
    int          halfLevel = Play(halfPlayer, b, half, scenario, 18.0f, 0.0);
    CHECK(fullLevel > 0);
    CHECK(halfLevel > 0);
    CHECK(std::abs(halfLevel - fullLevel / 2) <= 65535 / 100);  // to the pad's 1 % steps
    CHECK(Play(offPlayer, c, off, scenario, 15.0f, 0.0) == 0);
  }
}

namespace {

// the launch with the spinning wheels in the air (a jump, or the car on two wheels)
RumbleUG2Sample AirborneLaunch(double time, float slip) {
  RumbleUG2Sample s = Launch(time, slip);
  s.car.ground[2] = s.car.ground[3] = 0;
  return s;
}

RumbleUG2Sample AirborneDrift(double time, float skid) {
  RumbleUG2Sample s = Drift(time, skid);
  s.car.ground[2] = s.car.ground[3] = 0;
  return s;
}

// reversing at 8 m/s on the brake pedal with the wheels spinning backwards `slip` m/s faster than the car rolls: the
// game reports that as wheel minus road speed along the heading, so negative
RumbleUG2Sample ReverseSpin(double time, float slip) {
  RumbleUG2Sample s = Rolling(time, -8.0f);
  s.car.brake       = 1.0f;
  s.car.slip[2] = s.car.slip[3] = -slip;
  return s;
}

}  // namespace

TEST_CASE("a wheel off the road neither spins nor slides on the pad") {
  RumbleSettings s;
  TyrePads       pads;
  RumblePlayer   player(pads);
  CHECK(Play(player, pads, s, AirborneLaunch, 18.0f, 0.0) == 0);
  CHECK(Play(player, pads, s, AirborneDrift, 15.0f, 0.25) == 0);
}

TEST_CASE("the snapshot carries contact, slip and skid per wheel") {
  RumbleUG2Sample   in = Drift(0.0, 6.0f);
  in.car.slip[1]       = 2.5f;
  in.car.ground[0]     = 0;
  RumbleCarSnapshot s  = RumbleMakeCarSnapshot(kRumbleDriving, in.car);
  CHECK_FALSE(s.onGround[0]);
  CHECK(s.onGround[1]);
  CHECK(s.slip[1] == doctest::Approx(2.5f));
  CHECK(s.skid[2] == doctest::Approx(6.0f));
  CHECK(s.skid[3] == doctest::Approx(-6.0f));
}

TEST_CASE("reversing, wheels spinning backwards count as wheelspin, not as a lockup") {
  RumbleUG2Sample   in = ReverseSpin(0.0, 10.0f);
  RumbleCarSnapshot s  = RumbleMakeCarSnapshot(kRumbleDriving, in.car);
  CHECK(s.slip[2] == doctest::Approx(10.0f));

  RumbleSettings set;
  TyrePads       pads;
  RumblePlayer   player(pads);
  CHECK(Play(player, pads, set, ReverseSpin, 10.0f, 0.0) == 0);  // no throttle, so no wheelspin either
}

namespace {

// the tyre columns come just before the five output columns that end every line
std::string WithoutOutput(std::string line) {
  for (int i = 0; i < 5; i++) line = line.substr(0, line.find_last_of(','));
  return line;
}
std::string Tail(const std::string& line, size_t n) {
  std::string tyres = WithoutOutput(line);
  return tyres.size() < n ? tyres : tyres.substr(tyres.size() - n);
}

}  // namespace

TEST_CASE("the telemetry log ends with each wheel's contact, slip and skid, then the output") {
  std::string columns = ",ground0,ground1,ground2,ground3,slip0,slip1,slip2,slip3,skid0,skid1,skid2,skid3";
  CHECK(Tail(RumbleTelemetryHeader(), columns.size()) == columns);

  RumbleUG2Sample s = Drift(0.0, 6.0f);
  s.car.ground[1]   = 0;
  s.car.slip[3]     = -12.25f;
  std::string tail  = ",1,0,1,1,0.000,0.000,0.000,-12.250,0.000,0.000,6.000,-6.000";
  CHECK(Tail(RumbleTelemetryLine(s), tail.size()) == tail);
}

TEST_CASE("a skipped snapshot leaves the tyre columns empty") {
  RumbleUG2Sample s = Drift(0.0, 6.0f);
  s.carRead         = false;
  // the collision columns (ticket 13, last one the slide 0.000) come just before them
  CHECK(Tail(RumbleTelemetryLine(s), 18) == ",0.000" + std::string(12, ','));
}
