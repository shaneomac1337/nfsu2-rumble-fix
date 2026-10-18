// Host-side tests for the surface effects (ticket 07): bumps and landings from wheel-load spikes, kerbs, off-road
// textures, and smooth road playing no road texture of its own. Detectors are driven through RumbleDetectEvents, the textures through RumblePlayer.
// UG2 addresses and offsets: troikoss/nfsu2-re @ 1087484 (MIT), https://github.com/troikoss/nfsu2-re
#include "doctest.h"

#include "RumblePlayer.h"
#include "RumbleTestFloor.h"

namespace {

const double TICK = 1.0 / 60.0;

// a live tick of the player's car at the given speed (m/s along x), with each wheel carrying `load` car weights (as
// the game's raw tyre load, mass x 9.8 x load), on raw UG2 surface ids front / rear; the wheels on an axle with a
// surface id touch the ground (ground bytes 1), those on id 0 are in the air
RumbleUG2Car Car(float speed, float load = 0.0f, int surfaceFront = 1, int surfaceRear = 1) {
  RumbleUG2Car car = {};
  car.driverType   = 1;
  car.velocity[0]  = speed;
  car.speed        = speed;
  car.gear         = 4;
  car.mass         = 1400.0f;
  for (int i = 0; i < 4; i++) car.load[i] = load * car.mass * 9.8f;
  car.surface[0] = surfaceFront;
  car.surface[1] = surfaceRear;
  for (int i = 0; i < 4; i++) car.ground[i] = car.surface[i / 2] != 0 ? 1 : 0;
  return car;
}

RumbleDetectorInput At(double time, const RumbleUG2Car& car, RumbleGameState state = kRumbleDriving) {
  RumbleDetectorInput in = {};
  in.time                = time;
  in.car                 = car;
  in.snapshot            = RumbleMakeCarSnapshot(state, car);
  return in;
}

}  // namespace

// --- bumps and landings ---

namespace {

// the car at 30 m/s with the four wheels carrying `weights` car weights between them (as the game's raw tyre loads),
// and the first `wheelsOff` wheels off the ground (ground byte 0, no load)
RumbleUG2Car Loaded(float weights, int wheelsOff = 0) {
  RumbleUG2Car car = Car(30.0f);
  for (int i = 0; i < 4; i++) {
    bool off      = i < wheelsOff;
    car.load[i]   = off ? 0.0f : weights / (4 - wheelsOff) * car.mass * 9.8f;
    car.ground[i] = off ? 0 : 1;
  }
  return car;
}

// a stretch of road telemetry: the summed load per tick, from t on, with `wheelsOff` wheels in the air
struct Trace {
  RumbleDetectorState d;
  double              t       = 0.0;
  int                 bumps   = 0;
  int                 landings = 0;
  float               landing = 0.0f;  // the strongest landing so far
  RumbleEvents        last    = {};
  Trace& Tick(float weights, int wheelsOff = 0) {
    last = RumbleDetectEvents(d, At(t, Loaded(weights, wheelsOff)));
    bumps += last.bump ? 1 : 0;
    landings += last.landing > 0.0f ? 1 : 0;
    if (last.landing > landing) landing = last.landing;
    t += TICK;
    return *this;
  }
  Trace& Hold(float weights, double seconds, int wheelsOff = 0) {
    for (double end = t + seconds; t < end - TICK / 2;) Tick(weights, wheelsOff);
    return *this;
  }
};

}  // namespace

TEST_CASE("road texture under downforce is quiet: a washboard of load ripples never bumps") {
  // the drive of 2026-10-18 at ~37 m/s: the sum rests near 1.8 car weights and jumps to ~2.9 every quarter second
  Trace road;
  road.Hold(1.8f, 2.0);
  for (int seam = 0; seam < 20; seam++) road.Tick(2.9f).Tick(2.6f).Tick(2.3f).Hold(1.8f, 0.2);
  CHECK(road.bumps == 0);
  CHECK(road.landings == 0);
}

namespace {

// the jump of the 2026-10-18 drive (t = 169.8 s): off a crash on two wheels, 0.6 s with all four in the air, one wheel
// touches lightly and carries the car down a slope, then two wheels slam down with 2.3 car weights on them
void Jump(Trace& t) {
  t.Hold(1.0f, 1.0).Hold(0.4f, 1.0, 2);
  t.Hold(0.0f, 0.6, 4);
  t.Hold(0.8f, 0.15, 3).Hold(1.0f, 0.15, 2);
  for (int i = 0; i < 48; i++) t.Tick(1.1f - i * 0.022f, 3);
  t.Tick(2.3f, 2).Hold(2.6f, 0.15, 2).Hold(3.4f, 0.2, 1).Hold(1.3f, 0.5);
}

}  // namespace

TEST_CASE("a real jump lands once, and as a proper hit") {
  Trace jump;
  Jump(jump);
  CHECK(jump.landings == 1);
  CHECK(jump.landing > RUMBLE_HIT_HEAVY_MIN);
  // the drive's one-tick spike of 14 car weights, 0.8 s after the car was last in the air, is a bump
  jump.Hold(1.3f, 0.1).Tick(14.0f).Hold(1.3f, 0.5);
  CHECK(jump.landings == 1);
  CHECK(jump.last.landing == 0.0f);
}

TEST_CASE("a long jump lands harder than a short hop on two wheels with the same touchdown") {
  // a crest: two wheels leave the ground for a tenth of a second, the other two all but unloaded, then the same rise of
  // 2.3 car weights as the jump's touchdown
  Trace hop;
  hop.Hold(1.5f, 1.0).Hold(0.2f, 0.1, 2).Tick(2.5f).Hold(1.5f, 0.5);
  Trace jump;
  Jump(jump);
  REQUIRE(hop.landings == 1);
  CHECK(jump.landing > hop.landing);
}

TEST_CASE("a landing ends the spell in the air: the wheels that follow it down are no second landing") {
  // two wheels slam down while the other two are still up and bounce, then the rest come down
  Trace bounce;
  bounce.Hold(1.5f, 1.0).Hold(0.2f, 0.3, 2).Tick(2.5f, 2).Hold(0.6f, 0.15, 2).Tick(2.5f, 1).Hold(1.5f, 0.5);
  CHECK(bounce.landings == 1);
  // back on the ground, the next jump lands again
  bounce.Hold(0.0f, 0.5, 4).Tick(3.0f).Hold(1.5f, 0.5);
  CHECK(bounce.landings == 2);
}

TEST_CASE("a wheel-load spike is a bump, smooth driving is not") {
  RumbleDetectorState d;
  for (int i = 0; i < 30; i++) CHECK_FALSE(RumbleDetectEvents(d, At(i * TICK, Car(20.0f))).bump);
  RumbleEvents e = RumbleDetectEvents(d, At(30 * TICK, Car(20.0f, 0.15f)));
  CHECK(e.bump);
  CHECK(e.landing == 0.0f);
}

TEST_CASE("a bigger load spike is a stronger bump") {
  float last = -1.0f;
  for (float spike = 2.2f; spike <= 4.5f; spike += 0.75f) {
    Trace road;
    road.Hold(1.0f, 1.0).Tick(spike);
    REQUIRE(road.last.bump);
    CHECK(road.last.bumpStrength > last);
    last = road.last.bumpStrength;
  }
}

TEST_CASE("a big compression with every wheel on the ground is at most a bump, never a landing") {
  // the drive of 2026-10-18: over a dip the sum leaps for one tick from ~1.5 to ~14 car weights, all four wheels down
  Trace dip;
  dip.Hold(1.5f, 1.0).Tick(14.0f).Hold(1.2f, 0.5);
  CHECK(dip.landings == 0);
  CHECK(dip.bumps == 1);
  // a sustained compression to 4 car weights at speed, as through a fast dip
  Trace compression;
  compression.Hold(1.8f, 1.0).Hold(4.0f, 0.1).Hold(1.8f, 0.5);
  CHECK(compression.landings == 0);
  CHECK(compression.bumps == 1);
}

TEST_CASE("one spike is one hit, however long it lasts, and the next spike hits again") {
  RumbleDetectorState d;
  RumbleDetectEvents(d, At(0.0, Car(20.0f)));
  int hits = 0;
  for (int i = 1; i <= 60; i++) hits += RumbleDetectEvents(d, At(i * TICK, Car(20.0f, 0.3f))).bump ? 1 : 0;
  CHECK(hits == 1);
  for (int i = 61; i <= 120; i++) RumbleDetectEvents(d, At(i * TICK, Car(20.0f)));
  CHECK(RumbleDetectEvents(d, At(121 * TICK, Car(20.0f, 0.3f))).bump);
}

TEST_CASE("load spikes closer than 0.15 s are one hit") {
  RumbleDetectorState d;
  RumbleDetectEvents(d, At(0.0, Car(20.0f)));
  REQUIRE(RumbleDetectEvents(d, At(TICK, Car(20.0f, 0.3f))).bump);
  RumbleDetectEvents(d, At(2 * TICK, Car(20.0f)));
  CHECK_FALSE(RumbleDetectEvents(d, At(3 * TICK, Car(20.0f, 0.3f))).bump);
}

TEST_CASE("a load spike is not a bump when paused, in a replay, or right after a pause") {
  RumbleDetectorState d;
  RumbleDetectEvents(d, At(0.0, Car(20.0f)));
  CHECK_FALSE(RumbleDetectEvents(d, At(TICK, Car(20.0f, 0.3f), kRumblePaused)).bump);
  CHECK_FALSE(RumbleDetectEvents(d, At(2 * TICK, Car(20.0f, 0.3f), kRumbleReplay)).bump);
  // the first live tick after the pause has nothing to compare with
  CHECK_FALSE(RumbleDetectEvents(d, At(3 * TICK, Car(20.0f, 0.3f))).bump);
}

namespace {

// a 1400 kg car whose wheels carry the given shares of its weight, as the game's raw tyre loads (car+0x350, mass x
// 9.8 split over the wheels); a wheel with no load is in the air
RumbleUG2Car Weighted(float front, float rear) {
  RumbleUG2Car car = Car(20.0f);
  for (int i = 0; i < 4; i++) {
    float share   = i < 2 ? front : rear;
    car.load[i]   = share * 1400.0f * 9.8f;
    car.ground[i] = share > 0.0f ? 1 : 0;
  }
  return car;
}

}  // namespace

TEST_CASE("from the game's raw tyre loads: a kerb under the front wheels is a bump, a jump's landing is a landing") {
  RumbleDetectorState d;
  for (int i = 0; i < 60; i++) CHECK_FALSE(RumbleDetectEvents(d, At(i * TICK, Weighted(0.25f, 0.25f))).bump);
  // the front wheels hit a kerb: a car weight on each of them
  RumbleEvents kerb = RumbleDetectEvents(d, At(60 * TICK, Weighted(1.0f, 0.25f)));
  CHECK(kerb.bump);
  CHECK(kerb.landing == 0.0f);
  for (int i = 61; i < 120; i++) RumbleDetectEvents(d, At(i * TICK, Weighted(0.25f, 0.25f)));
  // half a second in the air, then all four wheels land with three car weights on them
  for (int i = 120; i < 150; i++) RumbleDetectEvents(d, At(i * TICK, Weighted(0.0f, 0.0f)));
  RumbleEvents landing = RumbleDetectEvents(d, At(150 * TICK, Weighted(0.75f, 0.75f)));
  CHECK(landing.landing > 0.0f);
}

// --- kerbs ---

namespace {

// UG2 surface ids from the surface table at 0x800F78 (unconfirmed live)
const int ROAD        = 1;
const int ROAD_WET    = 2;
const int ROAD_BRIDGE = 7;
const int DIRT        = 8;
const int GRAVEL      = 9;
const int ROUGH_ROAD  = 10;  // taken as kerbs
const int COBBLESTONE = 11;
const int STAIRS      = 12;
const int PUDDLE      = 13;
const int DEEP_WATER  = 14;
const int GRASS       = 15;
const int SIDEWALK    = 16;
const int WOOD        = 17;
const int METAL_GRATE = 25;
const int METAL       = 26;

// the bump events of driving `seconds` at `speed` on the given surfaces, after a second on plain road
int Bumps(float speed, int front, int rear, double seconds) {
  RumbleDetectorState d;
  double              t = 0.0;
  for (; t < 1.0; t += TICK) RumbleDetectEvents(d, At(t, Car(speed)));
  int bumps = 0;
  for (double end = t + seconds; t < end; t += TICK) bumps += RumbleDetectEvents(d, At(t, Car(speed, 0.0f, front, rear))).bump ? 1 : 0;
  return bumps;
}

}  // namespace

TEST_CASE("a kerb is a quick run of hits, and plain road has none") {
  CHECK(Bumps(20.0f, ROAD, ROAD, 1.0) == 0);
  int kerb = Bumps(20.0f, ROUGH_ROAD, ROUGH_ROAD, 1.0);
  CHECK(kerb >= 8);
  CHECK(kerb <= 20);
}

TEST_CASE("kerb hits come quicker and harder at speed, and not at a crawl") {
  CHECK(Bumps(1.0f, ROUGH_ROAD, ROUGH_ROAD, 1.0) == 0);
  CHECK(Bumps(30.0f, ROUGH_ROAD, ROAD, 1.0) > Bumps(8.0f, ROUGH_ROAD, ROAD, 1.0));

  RumbleDetectorState slow, fast;
  RumbleDetectEvents(slow, At(0.0, Car(8.0f)));
  RumbleDetectEvents(fast, At(0.0, Car(30.0f)));
  RumbleEvents a = RumbleDetectEvents(slow, At(TICK, Car(8.0f, 0.0f, ROUGH_ROAD, ROAD)));
  RumbleEvents b = RumbleDetectEvents(fast, At(TICK, Car(30.0f, 0.0f, ROUGH_ROAD, ROAD)));
  REQUIRE(a.bump);
  REQUIRE(b.bump);
  CHECK(b.bumpStrength > a.bumpStrength);
}

TEST_CASE("surface 16 (SIDEWALK) is plain road: crossing to and from it never knocks") {
  // in the first live drive 16 came and went every few seconds mid-road, so it isn't the pavement kerb
  CHECK(Bumps(10.0f, SIDEWALK, ROAD, 1.0) == 0);
  CHECK(Bumps(30.0f, SIDEWALK, SIDEWALK, 1.0) == 0);

  RumbleDetectorState d;
  double              t     = 0.0;
  int                 knock = 0;
  for (int i = 0; i < 20; i++)  // road and 16 swapping every quarter second
    for (double end = t + 0.25; t < end; t += TICK)
      knock += RumbleDetectEvents(d, At(t, Car(30.0f, 0.0f, i % 2 ? SIDEWALK : ROAD, ROAD))).bump ? 1 : 0;
  CHECK(knock == 0);
}

// --- textures, through the whole player ---

namespace {

// the same car with its engine running at cruising revs and the gas at `gas`
RumbleUG2Car Running(RumbleUG2Car car, float gas = 0.0f) {
  car.rpm    = 3000.0f;
  car.maxRpm = 8000.0f;
  car.gas    = gas;
  return car;
}

// the same car in a corner: its one car weight shifted so that `share` of it has moved across to wheels 0 and 3
RumbleUG2Car Cornering(RumbleUG2Car car, float share) {
  for (int i = 0; i < 4; i++) {
    float side    = i == 0 || i == 3 ? 1.0f + share : 1.0f - share;
    car.load[i]   = 0.25f * side * car.mass * 9.8f;
  }
  return Running(car, car.gas);
}

struct Pad : RumbleBackend {
  int  left = 0, right = 0;
  bool SetMotors(int pad, int l, int r) override {
    if (pad == 0) {
      left  = l;
      right = r;
    }
    return true;
  }
  bool QueryTriggerPads(double, int&, bool&) override { return false; }
  void SetTriggerPads(double, double, double, double) override {}
};

RumbleUG2Sample Sample(double time, const RumbleUG2Car& car, RumbleGameState state = kRumbleDriving) {
  RumbleUG2Sample s = {};
  s.time            = time;
  s.state           = state;
  s.carRead         = true;
  s.car             = car;
  s.focused         = true;
  return s;
}

// the loudest and quietest motor value (0-1) each side over a stretch of driving
struct Peak {
  double left = 0.0, right = 0.0;
  double lowLeft = 1.0, lowRight = 1.0;
  double Max() const { return left > right ? left : right; }
  bool   SteadyLeft() const { return left - lowLeft < 1e-4; }
};

struct Drive {
  Pad            pad;
  RumblePlayer   player{pad};
  RumbleSettings settings;
  double         t = 0.0;

  Peak For(double seconds, const RumbleUG2Car& car, RumbleGameState state = kRumbleDriving) {
    Peak p;
    for (double end = t + seconds; t < end - 1e-9; t += TICK) {
      player.Tick(Sample(t, car, state), true, settings, 0);
      if (pad.left / 65535.0 > p.left) p.left = pad.left / 65535.0;
      if (pad.right / 65535.0 > p.right) p.right = pad.right / 65535.0;
      if (pad.left / 65535.0 < p.lowLeft) p.lowLeft = pad.left / 65535.0;
      if (pad.right / 65535.0 < p.lowRight) p.lowRight = pad.right / 65535.0;
    }
    return p;
  }
};

}  // namespace

TEST_CASE("off-road surfaces play a rougher texture than tarmac, growing with speed") {
  const int offroad[] = {DIRT, GRAVEL, GRASS};
  for (int id : offroad) {
    Drive road, slow, fast;
    Peak  tarmac = road.For(1.0, Car(25.0f, 0.0f, ROAD, ROAD));
    Peak  gentle = slow.For(1.0, Car(8.0f, 0.0f, id, id));
    Peak  rough  = fast.For(1.0, Car(25.0f, 0.0f, id, id));
    CHECK(tarmac.left == 0.0);  // the heavy motor rolls off-road only
    CHECK(rough.left > 0.0);
    CHECK(rough.right > 2.0 * tarmac.right);
    CHECK(rough.Max() > gentle.Max());
  }
}

TEST_CASE("off-road at speed: a steady heavy roll that grows with speed, the grain on the light motor") {
  const int offroad[] = {DIRT, GRAVEL, GRASS};
  for (int id : offroad) {
    CAPTURE(id);
    Drive slow, fast;
    slow.For(0.25, Car(12.0f, 0.0f, id, id));
    fast.For(0.25, Car(28.0f, 0.0f, id, id));
    Peak a = slow.For(1.0, Car(12.0f, 0.0f, id, id));
    Peak b = fast.For(1.0, Car(28.0f, 0.0f, id, id));
    CHECK(a.lowLeft > 0.0);
    CHECK(a.SteadyLeft());
    CHECK(b.SteadyLeft());
    CHECK(b.left > a.left);
    CHECK(b.lowRight > 0.0);
    CHECK(b.right > b.lowRight + 0.02);  // the grain moves the light motor
  }
}

TEST_CASE("water: a steady heavy drag") {
  const int water[] = {PUDDLE, DEEP_WATER};
  for (int id : water) {
    CAPTURE(id);
    Drive d;
    d.For(0.25, Car(20.0f, 0.0f, id, id));
    Peak p = d.For(1.0, Car(20.0f, 0.0f, id, id));
    CHECK(p.lowLeft > 0.0);
    CHECK(p.SteadyLeft());
  }
}

TEST_CASE("off-road and water past the fatigue fade: the heavy roll is still there") {
  const int heavy[] = {DIRT, GRAVEL, GRASS, PUDDLE, DEEP_WATER};
  const float speeds[] = {8.0f, 25.0f};
  for (int id : heavy) {
    for (float speed : speeds) {
      CAPTURE(id);
      CAPTURE(speed);
      Drive d;
      d.For(11.0, Car(speed, 0.0f, id, id));  // well past the fatigue window
      Peak p = d.For(1.0, Car(speed, 0.0f, id, id));
      CHECK(p.lowLeft > 0.0);
      CHECK(p.SteadyLeft());
      CHECK(p.lowRight > 0.0);
    }
  }
}

TEST_CASE("a kerb strip at racing speed knocks the light motor only") {
  const float speeds[] = {15.0f, 25.0f, 35.0f, 50.0f};
  for (float speed : speeds) {
    CAPTURE(speed);
    Drive d;
    d.For(0.5, Car(speed, 0.0f, ROAD, ROAD));
    Peak strip = d.For(1.0, Car(speed, 0.0f, ROUGH_ROAD, ROUGH_ROAD));
    CHECK(strip.left == 0.0);
    CHECK(strip.right > 0.0);
  }
}

TEST_CASE("rough ground rattles the light motor only") {
  const int rough[] = {COBBLESTONE, STAIRS, WOOD, METAL_GRATE};
  for (int id : rough) {
    CAPTURE(id);
    Drive slow, fast;
    Peak  a = slow.For(1.0, Car(8.0f, 0.0f, id, id));
    Peak  b = fast.For(1.0, Car(28.0f, 0.0f, id, id));
    CHECK(a.left == 0.0);
    CHECK(b.left == 0.0);
    CHECK(b.right > 0.0);
    CHECK(b.right > a.right);
  }
}

TEST_CASE("cruising on smooth road with the engine off plays no road texture at all") {
  const int roads[] = {ROAD, SIDEWALK};
  const float speeds[] = {5.0f, 20.0f, 60.0f};
  for (int id : roads) {
    for (float speed : speeds) {
      CAPTURE(id);
      CAPTURE(speed);
      Drive d;
      d.For(0.5, Car(speed, 0.0f, id, id));
      CHECK(d.For(1.0, Car(speed, 0.0f, id, id)).Max() == 0.0);
    }
  }
}

TEST_CASE("driving straight on smooth road plays nothing, on or off the gas, even past the fatigue window") {
  const int   roads[] = {ROAD, ROAD_WET, ROAD_BRIDGE, SIDEWALK, METAL};
  const float gas[]   = {0.0f, 1.0f};
  for (int id : roads) {
    for (float pedal : gas) {
      CAPTURE(id);
      CAPTURE(pedal);
      Drive d;
      d.settings.intensity = 2.0f;  // turned all the way up, so anything playing would clear the floor
      CHECK(d.For(1.0, Cornering(Running(Car(20.0f, 0.0f, id, id), pedal), 0.0f)).Max() == 0.0);
      CHECK(d.For(11.0, Cornering(Running(Car(20.0f, 0.0f, id, id), pedal), 0.03f)).Max() == 0.0);
    }
  }
}

// --- tyre feel: the tyres working in a corner, with each surface's own grain ---

TEST_CASE("a corner works the tyres: the light motor grows with the cornering load, the heavy motor stays still") {
  Drive weave, bend, hard;
  weave.For(0.5, Cornering(Car(20.0f), 0.08f));
  bend.For(0.5, Cornering(Car(20.0f), 0.35f));
  hard.For(0.5, Cornering(Car(20.0f), 0.7f));
  Peak a = weave.For(1.0, Cornering(Car(20.0f), 0.08f));
  Peak b = bend.For(1.0, Cornering(Car(20.0f), 0.35f));
  Peak c = hard.For(1.0, Cornering(Car(20.0f), 0.7f));
  CHECK(a.Max() == 0.0);  // weaving on a straight
  CHECK(b.left == 0.0);
  CHECK(c.left == 0.0);
  CHECK(b.lowRight > 0.0);
  CHECK(c.lowRight > b.lowRight);
  CHECK(c.right < 0.35);  // under the medium gear knock
}

TEST_CASE("each smooth surface has its own tyre feel in a corner, so a change of tarmac is felt") {
  const int roads[] = {ROAD, ROAD_WET, SIDEWALK, METAL};
  Peak      feel[4];
  for (int i = 0; i < 4; i++) {
    Drive d;
    d.For(0.5, Cornering(Car(20.0f, 0.0f, roads[i], roads[i]), 0.5f));
    feel[i] = d.For(1.0, Cornering(Car(20.0f, 0.0f, roads[i], roads[i]), 0.5f));
    CHECK(feel[i].left == 0.0);
    CHECK(feel[i].lowRight > 0.0);
  }
  CHECK(feel[1].right < feel[0].right);  // wet road gives less
  double ripple[4];
  for (int i = 0; i < 4; i++) ripple[i] = feel[i].right - feel[i].lowRight;
  CHECK(ripple[2] > ripple[0]);  // concrete is grainier than road
  CHECK(ripple[3] > ripple[0]);  // metal buzzes
  for (int i = 0; i < 4; i++)
    for (int j = i + 1; j < 4; j++) CHECK((feel[i].right != feel[j].right || feel[i].lowRight != feel[j].lowRight));
}

TEST_CASE("straightening out eases the tyre feel away through the floor, without a click, and it stays off") {
  Drive d;
  d.For(0.5, Cornering(Car(20.0f), 0.6f));
  REQUIRE(d.For(1.0, Cornering(Car(20.0f), 0.6f)).lowRight > 0.0);
  bool off = false;
  for (int i = 0; i < 60; i++) {  // straight again, tick by tick for a second
    d.For(TICK, Cornering(Car(20.0f), 0.0f));
    CHECK(d.pad.left == 0);
    CHECK(RumbleOffOrAboveFloor(d.pad.right, 1));
    if (off) CHECK(d.pad.right == 0);
    if (d.pad.right == 0) off = true;
  }
  CHECK(off);
}

TEST_CASE("a long corner keeps the tyre feel through the fatigue fade") {
  Drive d;
  d.For(11.0, Cornering(Car(20.0f), 0.5f));
  Peak p = d.For(1.0, Cornering(Car(20.0f), 0.5f));
  CHECK(p.lowRight > 0.0);
  CHECK(p.left == 0.0);
}

TEST_CASE("slowing to a stop mid-corner fades the tyre feel out, and a stopped car is silent") {
  Drive d;
  d.For(0.5, Cornering(Car(20.0f), 0.6f));
  REQUIRE(d.For(1.0, Cornering(Car(20.0f), 0.6f)).lowRight > 0.0);
  bool off = false;
  for (int step = 40; step >= 0; step--) {  // 20 m/s to a stop over 2 s
    float speed = step * 0.5f;
    CAPTURE(speed);
    Peak p = d.For(0.05, Cornering(Car(speed), 0.6f));
    CHECK(p.left == 0.0);
    if (off) CHECK(p.right == 0.0);
    if (p.right == 0.0) off = true;
  }
  CHECK(off);
  CHECK(d.For(1.0, Cornering(Car(0.0f), 0.6f)).Max() == 0.0);
}

TEST_CASE("the tyre feel is scaled by the Tyres setting, and silent in menus and the countdown") {
  Drive off, menus, grid;
  off.settings.category[kRumbleTyres] = 0.0f;
  CHECK(off.For(1.0, Cornering(Car(20.0f), 0.6f)).Max() == 0.0);
  CHECK(menus.For(1.0, Cornering(Car(20.0f), 0.6f), kRumbleMenus).Max() == 0.0);
  Peak hum = grid.For(1.0, Cornering(Car(20.0f), 0.6f), kRumbleCountdown);
  Drive idle;
  CHECK(hum.right == idle.For(1.0, Running(Car(20.0f)), kRumbleCountdown).right);  // the engine on the grid, nothing more
}

TEST_CASE("a wheel in the air feels no road: the tyre feel comes from the wheels on the ground only") {
  Drive d;
  CHECK(d.For(1.0, Cornering(Car(20.0f, 0.0f, 0, 0), 0.6f)).Max() == 0.0);
}

TEST_CASE("a stopped car has no road to feel: both motors are still at a standstill") {
  Drive stopped, countdown;
  CHECK(stopped.For(1.0, Car(0.0f)).Max() == 0.0);
  CHECK(countdown.For(1.0, Car(0.0f), kRumbleCountdown).Max() == 0.0);
}

TEST_CASE("off-road surfaces are silent at a standstill too") {
  Drive d;
  CHECK(d.For(1.0, Car(0.0f, 0.0f, GRASS, GRASS)).Max() == 0.0);
}

TEST_CASE("the pre-race intro (fly-by, pre-race) and the autopilot play nothing, not even the tyre feel") {
  Drive intro, autopilot;
  CHECK(intro.For(0.5, Cornering(Car(20.0f), 0.6f), kRumbleIntro).Max() == 0.0);
  CHECK(autopilot.For(0.5, Cornering(Car(20.0f), 0.6f), kRumbleAutopilot).Max() == 0.0);
}

TEST_CASE("the hardest corner flat out on tarmac is never louder than any event") {
  Drive base;
  double corner = base.For(1.0, Cornering(Car(90.0f), 1.0f)).Max();
  REQUIRE(corner > 0.0);

  // the faintest knock: a load spike just over the threshold, twice the running level
  Drive bump;
  bump.settings.category[kRumbleImpacts] = 0.0f;
  bump.For(0.5, Car(0.0f, 0.25f, 0, 0));
  double knock = bump.For(TICK, Car(0.0f, 0.51f, 0, 0)).Max();
  CHECK(knock > corner);

  // the faintest hit: a speed drop just over 4 m/s
  Drive hit;
  hit.For(0.5, Car(20.0f, 0.0f, 0, 0));
  double impact = hit.For(TICK, Car(15.9f, 0.0f, 0, 0)).Max();
  CHECK(impact > corner);

  // the faintest kerb knock, at a crawl
  Drive kerb;
  kerb.For(0.5, Car(3.5f, 0.0f, 0, 0));
  double strip = kerb.For(TICK, Car(3.5f, 0.0f, ROUGH_ROAD, 0)).Max();
  CHECK(strip > corner);
}

TEST_CASE("an impact ducks the off-road texture") {
  Drive d;
  d.settings.category[kRumbleImpacts] = 0.1f;  // a hit that barely registers on the light motor only
  Peak gravel = d.For(1.0, Car(25.0f, 0.0f, GRAVEL, GRAVEL));
  d.For(TICK, Car(19.0f, 0.0f, GRAVEL, GRAVEL));  // hit: 6 m/s lost
  Peak ducked = d.For(0.3, Car(19.0f, 0.0f, GRAVEL, GRAVEL));
  CHECK(ducked.left < 0.5 * gravel.left);
  Peak back = d.For(1.0, Car(25.0f, 0.0f, GRAVEL, GRAVEL));  // back up to speed: speeding up is no hit
  CHECK(back.left > 0.7 * gravel.left);
}

TEST_CASE("a long stretch off-road fades the texture, which comes back after a spell on tarmac") {
  Drive d;
  Peak  start = d.For(1.0, Car(25.0f, 0.0f, GRASS, GRASS));
  d.For(8.0, Car(25.0f, 0.0f, GRASS, GRASS));
  Peak faded = d.For(1.0, Car(25.0f, 0.0f, GRASS, GRASS));
  CHECK(faded.right < 0.7 * start.right);
  CHECK(faded.right > 0.5 * start.right);
  CHECK(faded.left < start.left);  // the heavy roll fades too, but only as far as the floor: it stays felt
  CHECK(faded.lowLeft > 0.0);

  d.For(3.0, Car(25.0f, 0.0f, 0, 0));  // airborne, no surface: quiet
  Peak again = d.For(1.0, Car(25.0f, 0.0f, GRASS, GRASS));
  CHECK(again.Max() > 0.9 * start.Max());
}

TEST_CASE("the Surface setting scales the textures and the knocks, and 0 turns them off") {
  Drive full, half, off;
  half.settings.category[kRumbleSurface] = 0.5f;
  off.settings.category[kRumbleSurface]  = 0.0f;
  Peak a = full.For(1.0, Car(25.0f, 0.0f, GRAVEL, GRAVEL));
  Peak b = half.For(1.0, Car(25.0f, 0.0f, GRAVEL, GRAVEL));
  CHECK(b.Max() == doctest::Approx(0.5 * a.Max()).epsilon(0.05));
  CHECK(off.For(1.0, Car(25.0f, 0.0f, ROUGH_ROAD, ROUGH_ROAD)).Max() == 0.0);
}
