// Host-side tests for the UG2 event detectors: scripted car snapshots with timestamps in, detected events out.
#include "doctest.h"

#include "RumbleDetectors.h"

namespace {

const double TICK = 1.0 / 60.0;

// a tick of the player's car in a live race at the given speed (m/s along x)
RumbleDetectorInput At(double time, float speed, RumbleGameState state = kRumbleDriving) {
  RumbleUG2Car car = {};
  car.driverType   = 1;
  car.velocity[0]  = speed;
  car.speed        = speed;
  car.gear         = 4;

  RumbleDetectorInput in = {};
  in.time                = time;
  in.car                 = car;
  in.snapshot            = RumbleMakeCarSnapshot(state, car);
  return in;
}

}  // namespace

TEST_CASE("a speed drop of more than 4 m/s in one tick is an impact") {
  RumbleDetectorState d;
  CHECK(RumbleDetectEvents(d, At(0.0, 30.0f)).impact == 0.0f);
  CHECK(RumbleDetectEvents(d, At(TICK, 22.0f)).impact > 0.0f);
}

TEST_CASE("braking, even hard, and a drop of 4 m/s or less are not impacts") {
  RumbleDetectorState d;
  // 1.2 g of braking for two seconds
  for (int i = 0; i < 120; i++) CHECK(RumbleDetectEvents(d, At(i * TICK, 60.0f - 12.0f * (float)(i * TICK))).impact == 0.0f);
  RumbleDetectEvents(d, At(2.0, 30.0f));
  CHECK(RumbleDetectEvents(d, At(2.0 + TICK, 26.1f)).impact == 0.0f);
}

TEST_CASE("speeding up is never an impact") {
  RumbleDetectorState d;
  RumbleDetectEvents(d, At(0.0, 10.0f));
  CHECK(RumbleDetectEvents(d, At(TICK, 30.0f)).impact == 0.0f);
}

TEST_CASE("a second drop within 0.15 s of an impact is not another impact, one after it is") {
  RumbleDetectorState d;
  RumbleDetectEvents(d, At(0.0, 40.0f));
  REQUIRE(RumbleDetectEvents(d, At(TICK, 30.0f)).impact > 0.0f);
  CHECK(RumbleDetectEvents(d, At(2 * TICK, 20.0f)).impact == 0.0f);
  CHECK(RumbleDetectEvents(d, At(0.10, 20.0f)).impact == 0.0f);
  CHECK(RumbleDetectEvents(d, At(0.10 + TICK, 10.0f)).impact == 0.0f);
  RumbleDetectEvents(d, At(0.16, 10.0f));
  CHECK(RumbleDetectEvents(d, At(0.16 + TICK, 2.0f)).impact > 0.0f);
}

TEST_CASE("a bigger drop is a stronger impact, up to full strength") {
  float last = 0.0f;
  for (float drop = 5.0f; drop <= 15.0f; drop += 2.5f) {
    RumbleDetectorState d;
    RumbleDetectEvents(d, At(0.0, 50.0f));
    float impact = RumbleDetectEvents(d, At(TICK, 50.0f - drop)).impact;
    CHECK(impact > last);
    CHECK(impact <= 1.0f);
    last = impact;
  }
  RumbleDetectorState d;
  RumbleDetectEvents(d, At(0.0, 60.0f));
  CHECK(RumbleDetectEvents(d, At(TICK, 0.0f)).impact == 1.0f);
}

TEST_CASE("a just-over-threshold drop is a light hit, a wall at speed is a hard one") {
  RumbleDetectorState light, hard;
  RumbleDetectEvents(light, At(0.0, 20.0f));
  RumbleDetectEvents(hard, At(0.0, 40.0f));
  CHECK(RumbleDetectEvents(light, At(TICK, 15.5f)).impact < 0.4f);
  CHECK(RumbleDetectEvents(hard, At(TICK, 15.0f)).impact > 0.8f);
}

TEST_CASE("speed lost across a hitch or a gap in the ticks is not an impact") {
  RumbleDetectorState d;
  RumbleDetectEvents(d, At(0.0, 40.0f));
  CHECK(RumbleDetectEvents(d, At(0.5, 30.0f)).impact == 0.0f);
}

TEST_CASE("nothing is compared across a pause, a replay or the front end") {
  RumbleGameState silent[] = {kRumblePaused, kRumbleReplay, kRumbleMenus};
  for (RumbleGameState state : silent) {
    RumbleDetectorState d;
    RumbleDetectEvents(d, At(0.0, 40.0f));
    CHECK(RumbleDetectEvents(d, At(TICK, 10.0f, state)).impact == 0.0f);
    // the first live tick after it has nothing to compare with
    CHECK(RumbleDetectEvents(d, At(2 * TICK, 0.0f)).impact == 0.0f);
  }
}

TEST_CASE("after a skipped tick the next one has nothing to compare with") {
  RumbleDetectorState d;
  RumbleDetectEvents(d, At(0.0, 40.0f));
  RumbleResetDetectors(d);
  CHECK(RumbleDetectEvents(d, At(TICK, 10.0f)).impact == 0.0f);
}
