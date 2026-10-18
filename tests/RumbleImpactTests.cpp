// Host-side tests for the impact and landing pulse (rumble-feel ticket 03): a short heavy-motor punch with a
// light-motor rattle as the tail. Driven only through RumbleEffects::Update.
#include "doctest.h"

#include "RumbleSurfaces.h"

namespace {

const double TICK = 1.0 / 60.0;

RumbleCarSnapshot Driving(float speed = 20.0f, int surface = kSurfaceTarmac) {
  RumbleCarSnapshot car = {};
  car.state             = kRumbleDriving;
  car.speed             = speed;
  car.nWheels           = 4;
  for (int i = 0; i < 4; i++) {
    car.onGround[i] = true;
    car.surface[i]  = surface;
  }
  return car;
}

RumbleEvents Impact(float strength) {
  RumbleEvents e = {};
  e.impact       = strength;
  return e;
}

RumbleEvents Landing(float strength) {
  RumbleEvents e = {};
  e.landing      = strength;
  return e;
}

double Share(int level) { return level / 65535.0; }

// one pulse from t = 0, sampled every tick to `to`: the last tick at which each motor was non-zero
struct Trace {
  RumbleLevels first      = {};
  double       lastLeft   = -1.0;  // -1: never on
  double       lastRight  = -1.0;
  bool         rightAfter = false;  // light motor on in the tick after the heavy motor stopped
};

Trace Play(const RumbleEvents& e, const RumbleSettings& s, double to = 1.5) {
  RumbleEffects fx;
  Trace         tr;
  tr.first          = fx.Update(Driving(), e, 0.0, s);
  RumbleLevels prev = tr.first;
  if (tr.first.left > 0) tr.lastLeft = 0.0;
  if (tr.first.right > 0) tr.lastRight = 0.0;
  for (double t = TICK; t <= to + 1e-9; t += TICK) {
    RumbleLevels out = fx.Update(Driving(), RumbleEvents(), t, s);
    if (out.left > 0) tr.lastLeft = t;
    if (out.right > 0) tr.lastRight = t;
    if (prev.left > 0 && out.left == 0 && out.right > 0) tr.rightAfter = true;
    prev = out;
  }
  return tr;
}

}  // namespace

TEST_CASE("a strong impact is a full heavy punch that is over by about 0.3 s, with a light rattle after it") {
  RumbleSettings s;
  Trace          tr = Play(Impact(1.0f), s);
  CHECK(Share(tr.first.left) == doctest::Approx(1.0).epsilon(0.001));
  CHECK(tr.first.right > 0);
  CHECK(tr.lastLeft >= 0.1);  // the punch holds long enough to spin the heavy motor up
  CHECK(tr.lastLeft <= 0.3);
  CHECK(tr.rightAfter);
  CHECK(tr.lastRight > tr.lastLeft);
  CHECK(tr.lastRight < 0.8);  // the rattle is short, well under the old 1.2 s heavy tail
}

TEST_CASE("a weak impact, like a light tap on a car, plays only the light motor") {
  float strengths[] = {0.15f, 0.3f, 0.4f};
  for (float strength : strengths) {
    CAPTURE(strength);
    RumbleSettings s;
    Trace          tr = Play(Impact(strength), s);
    CHECK(tr.lastLeft < 0.0);  // the heavy motor never ran
    CHECK(tr.first.right > 0);
  }
}

TEST_CASE("a landing has the same punch and rattle, gated the same way") {
  RumbleSettings s;
  s.category[kRumbleImpacts] = 0.0f;  // landings are Surface effects
  Trace big                  = Play(Landing(1.0f), s);
  CHECK(Share(big.first.left) == doctest::Approx(1.0).epsilon(0.001));
  CHECK(big.lastLeft >= 0.1);
  CHECK(big.lastLeft <= 0.3);
  CHECK(big.rightAfter);
  CHECK(big.lastRight < 0.8);

  Trace small = Play(Landing(0.3f), s);
  CHECK(small.lastLeft < 0.0);
  CHECK(small.first.right > 0);
}

TEST_CASE("textures stay ducked while the punch and its rattle play") {
  RumbleSettings s;
  RumbleEffects  fx;
  fx.SetSurfaceTable(RumbleUG2SurfaceWaves, kSurfaceClassCount);
  RumbleCarSnapshot gravel = Driving(25.0f, kSurfaceOffroad);
  double            t      = 0.0;
  int               plain  = 0;
  for (; t < 1.0; t += TICK) {
    RumbleLevels out = fx.Update(gravel, RumbleEvents(), t, s);
    if (out.left > plain) plain = out.left;
  }
  REQUIRE(plain > 0);

  RumbleLevels out = fx.Update(gravel, Impact(1.0f), t, s);
  REQUIRE(Share(out.left) == doctest::Approx(1.0).epsilon(0.001));
  double hit = t;
  // from the end of the heavy punch until the rattle has nearly run out, the off-road roll stays ducked
  int ducked = 0;
  for (t += TICK; t < hit + 0.4; t += TICK) {
    out = fx.Update(gravel, RumbleEvents(), t, s);
    if (t >= hit + 0.32 && out.left > ducked) ducked = out.left;
  }
  CHECK(ducked < plain / 2);
}
