// Host-side tests for the whole UG2 path in one player: sampled ticks (game state, focus, raw car) in, detected
// events and pad output out, plus the watchdog and pad selection. A fake backend stands in for XInput.
#include "doctest.h"

#include "RumblePlayer.h"

namespace {

const double TICK = 1.0 / 60.0;

struct Pads : RumbleBackend {
  int left[RUMBLE_MAX_PADS]  = {-1, -1, -1, -1};  // last values per pad, -1 = never set
  int right[RUMBLE_MAX_PADS] = {-1, -1, -1, -1};

  bool SetMotors(int pad, int l, int r) override {
    left[pad]  = l;
    right[pad] = r;
    return true;
  }
  bool QueryTriggerPads(double, int&, bool&) override { return false; }  // no Windows.Gaming.Input
  void SetTriggerPads(double, double, double, double) override {}

  bool Rumbling(int pad) const { return left[pad] > 0 || right[pad] > 0; }
};

RumbleUG2Globals Globals(RumbleGameState state) {
  RumbleUG2Globals g = {};
  g.flowManager      = state == kRumbleMenus ? 3 : 6;
  g.hasGameFlow      = true;
  g.gameFlow         = state == kRumblePaused ? 6 : 4;
  g.hasReplay        = true;
  g.replay           = state == kRumbleReplay ? 1 : 0;
  g.hasRaceStage     = true;
  g.raceStage        = state == kRumbleCountdown ? 3 : state == kRumbleIntro ? 1 : 4;
  return g;
}

RumbleUG2Sample Sample(double time, float speed, RumbleGameState state = kRumbleDriving) {
  RumbleUG2Sample s = {};
  s.time            = time;
  s.globals         = Globals(state);
  s.state           = RumbleClassifyGameState(s.globals);
  s.carRead         = true;
  s.car.driverType  = 1;
  s.car.velocity[0] = speed;
  s.car.speed       = speed;
  s.car.gear        = 4;
  return s;
}

// drives at 40 m/s, then hits a wall (40 -> 10 m/s) on the second tick; returns the events of the hit tick
RumbleEvents Crash(RumblePlayer& player, const RumbleSettings& s, int pad = 0, RumbleGameState state = kRumbleDriving,
                   bool focused = true) {
  player.Tick(Sample(0.0, 40.0f, state), focused, s, pad);
  return player.Tick(Sample(TICK, 10.0f, state), focused, s, pad);
}

}  // namespace

TEST_CASE("hitting a wall in a race rumbles pad 0, and the hit dies away") {
  RumbleSettings s;
  Pads           pads;
  RumblePlayer   player(pads);
  RumbleEvents   hit = Crash(player, s);
  CHECK(hit.impact > 0.0f);
  CHECK(pads.left[0] > 0);
  CHECK(pads.right[0] > 0);

  for (double t = 2 * TICK; t < 2.0; t += TICK) player.Tick(Sample(t, 10.0f), true, s, 0);
  CHECK(pads.left[0] == 0);
  CHECK(pads.right[0] == 0);
}

TEST_CASE("driving without a speed drop leaves the pad still") {
  RumbleSettings s;
  Pads           pads;
  RumblePlayer   player(pads);
  for (int i = 0; i < 60; i++) CHECK(player.Tick(Sample(i * TICK, 40.0f - 0.1f * i), true, s, 0).impact == 0.0f);
  CHECK_FALSE(pads.Rumbling(0));
}

TEST_CASE("the Impacts setting scales the hit, and 0 turns it off") {
  RumbleSettings full, half, off;
  half.category[kRumbleImpacts] = 0.5f;
  off.category[kRumbleImpacts]  = 0.0f;
  Pads         a, b, c;
  RumblePlayer pa(a), pb(b), pc(c);
  Crash(pa, full);
  Crash(pb, half);
  Crash(pc, off);
  CHECK(b.right[0] > 0);
  CHECK(b.right[0] < a.right[0]);
  CHECK_FALSE(c.Rumbling(0));
}

TEST_CASE("a crash is silent while the AI drives the player's car (driver type 2)") {
  RumbleSettings s;
  Pads           pads;
  RumblePlayer   player(pads);
  RumbleUG2Sample before = Sample(0.0, 40.0f), hit = Sample(TICK, 10.0f);
  before.car.driverType = hit.car.driverType = 2;
  player.Tick(before, true, s, 0);
  CHECK(player.Tick(hit, true, s, 0).impact == 0.0f);
  CHECK_FALSE(pads.Rumbling(0));
}

TEST_CASE("a crash is silent when paused, in menus, in a replay, in the pre-race intro and in the countdown") {
  RumbleGameState silent[] = {kRumblePaused, kRumbleMenus, kRumbleReplay, kRumbleIntro, kRumbleCountdown};
  for (RumbleGameState state : silent) {
    RumbleSettings s;
    Pads           pads;
    RumblePlayer   player(pads);
    Crash(player, s, 0, state);
    CHECK_FALSE(pads.Rumbling(0));
  }
}

TEST_CASE("a crash is silent while the game doesn't have focus") {
  RumbleSettings s;
  Pads           pads;
  RumblePlayer   player(pads);
  Crash(player, s, 0, kRumbleDriving, false);
  CHECK_FALSE(pads.Rumbling(0));
}

TEST_CASE("pausing, alt-tabbing or entering a replay mid-hit stops the motors on the next tick") {
  RumbleGameState stops[] = {kRumblePaused, kRumbleMenus, kRumbleReplay};
  for (RumbleGameState state : stops) {
    RumbleSettings s;
    Pads           pads;
    RumblePlayer   player(pads);
    Crash(player, s);
    REQUIRE(pads.Rumbling(0));
    player.Tick(Sample(2 * TICK, 10.0f, state), true, s, 0);
    CHECK_FALSE(pads.Rumbling(0));
  }
  RumbleSettings s;
  Pads           pads;
  RumblePlayer   player(pads);
  Crash(player, s);
  player.Tick(Sample(2 * TICK, 10.0f), false, s, 0);
  CHECK_FALSE(pads.Rumbling(0));
}

TEST_CASE("the watchdog stops a hit when the ticks stop or focus is lost between ticks") {
  RumbleSettings s;
  Pads           pads;
  RumblePlayer   player(pads);
  Crash(player, s);
  player.Watchdog(TICK + 0.1, true, s);
  REQUIRE(pads.Rumbling(0));
  player.Watchdog(TICK + 0.3, true, s);  // the world stopped stepping (offline pause, front end)
  CHECK_FALSE(pads.Rumbling(0));

  Pads         other;
  RumblePlayer second(other);
  Crash(second, s);
  second.Watchdog(TICK + 0.01, false, s);
  CHECK_FALSE(other.Rumbling(0));
}

TEST_CASE("a tick whose car read faulted plays nothing and the watchdog then stops the motors") {
  RumbleSettings  s;
  Pads            pads;
  RumblePlayer    player(pads);
  RumbleUG2Sample bad = Sample(TICK, 10.0f);
  bad.carRead         = false;
  player.Tick(Sample(0.0, 40.0f), true, s, 0);
  CHECK(player.Tick(bad, true, s, 0).impact == 0.0f);
  CHECK_FALSE(pads.Rumbling(0));
  // and the tick after the fault has nothing to compare with
  CHECK(player.Tick(Sample(2 * TICK, 0.0f), true, s, 0).impact == 0.0f);
}

TEST_CASE("Stop zeroes the pad for the DLL-detach path") {
  RumbleSettings s;
  Pads           pads;
  RumblePlayer   player(pads);
  Crash(player, s);
  player.Stop(TICK, s);
  CHECK_FALSE(pads.Rumbling(0));
}

TEST_CASE("the rumble goes to the chosen pad and only to it") {
  RumbleSettings s;
  Pads           pads;
  RumblePlayer   player(pads);
  Crash(player, s, 2);
  CHECK(pads.Rumbling(2));
  CHECK_FALSE(pads.Rumbling(0));
  CHECK_FALSE(pads.Rumbling(1));
  CHECK_FALSE(pads.Rumbling(3));
}

namespace {

void Read(RumblePadPicker& picker, bool c0, unsigned p0, bool c1, unsigned p1, bool c2 = false, unsigned p2 = 0) {
  RumblePadReading pads[RUMBLE_MAX_PADS] = {{c0, p0}, {c1, p1}, {c2, p2}, {false, 0}};
  picker.Update(pads);
}

}  // namespace

TEST_CASE("a fixed pad setting is that pad, whatever is connected") {
  RumblePadPicker picker;
  Read(picker, true, 1, true, 1);
  for (int pad = 0; pad < RUMBLE_MAX_PADS; pad++) CHECK(picker.Pad(pad) == pad);
}

TEST_CASE("pad selection defaults to pad 0, as XtendedInput 2.7 reads it") {
  RumblePadPicker picker;
  CHECK(picker.Pad(RumbleReadPad(mINI::INIStructure())) == 0);
}

TEST_CASE("last active is the pad that was last used") {
  RumblePadPicker picker;
  Read(picker, true, 10, true, 20);
  Read(picker, true, 10, true, 21);  // pad 1 moved
  CHECK(picker.Pad(RUMBLE_PAD_LAST_ACTIVE) == 1);
  Read(picker, true, 11, true, 21);  // now pad 0
  CHECK(picker.Pad(RUMBLE_PAD_LAST_ACTIVE) == 0);
  Read(picker, true, 11, true, 21);  // nobody touched anything: it stays
  CHECK(picker.Pad(RUMBLE_PAD_LAST_ACTIVE) == 0);
}

TEST_CASE("last active starts on the first connected pad and leaves a pad that is unplugged") {
  RumblePadPicker picker;
  CHECK(picker.Pad(RUMBLE_PAD_LAST_ACTIVE) == 0);  // nothing read yet
  Read(picker, false, 0, false, 0, true, 5);
  CHECK(picker.Pad(RUMBLE_PAD_LAST_ACTIVE) == 2);
  Read(picker, false, 0, true, 7, true, 6);
  CHECK(picker.Pad(RUMBLE_PAD_LAST_ACTIVE) == 2);
  Read(picker, false, 0, true, 7, false, 0);  // pad 2 unplugged
  CHECK(picker.Pad(RUMBLE_PAD_LAST_ACTIVE) == 1);
}

TEST_CASE("a pad plugged in is not active until it is used") {
  RumblePadPicker picker;
  Read(picker, true, 3, false, 0);
  Read(picker, true, 3, true, 900);  // pad 1 appears with some packet number
  CHECK(picker.Pad(RUMBLE_PAD_LAST_ACTIVE) == 0);
}

// --- collision events (ticket 13) ---

TEST_CASE("a sample's contacts reach the detectors: a wall hit at steady speed rumbles, a barrier slide scrapes") {
  Pads           pads;
  RumblePlayer   player(pads);
  RumbleSettings s;
  player.Tick(Sample(0.0, 40.0f), true, s, 0);

  RumbleUG2Sample hit         = Sample(TICK, 40.0f);
  hit.collisions.contacts     = 1;
  hit.collisions.time         = TICK;
  hit.collisions.hitInput     = 8.0f;
  hit.collisions.hitKind      = kRumbleHitWall;
  hit.collisions.slideSpeed   = 14.0f;
  RumbleEvents e              = player.Tick(hit, true, s, 0);
  CHECK(e.impact > 0.0f);
  CHECK(e.scrapeSpeed == 14.0f);
  CHECK(pads.Rumbling(0));
}
