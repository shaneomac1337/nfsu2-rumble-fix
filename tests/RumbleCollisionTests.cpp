// Host-side tests for the collision-event path (ticket 13): contacts on the player's car summed per tick, the
// impacts and scrapes they make, the speed-drop fallback, and the bytes of the collision hook.
// UG2 addresses and layouts: troikoss/nfsu2-re @ 1087484 (MIT), https://github.com/troikoss/nfsu2-re
#include "doctest.h"

#include "RumbleCollisions.h"
#include "RumbleDetectors.h"

namespace {

// one AddImpulse call on the player's car: impulse along x, against a body of the given type
RumbleContactReading Contact(int otherType, float impulse, float slide = 0.0f, float mass = 1.3f, float normalZ = 0.0f) {
  RumbleContactReading c = {};
  c.otherType            = otherType;
  c.otherNormalZ         = normalZ;
  c.impulse[0]           = impulse;
  c.slideSpeed           = slide;
  c.mass                 = mass;
  return c;
}

const double TICK = 1.0 / 60.0;

// a tick of the player's car at the given speed (m/s along x), with the contacts since the last tick
RumbleDetectorInput Tick(double time, float speed, RumbleCollisionFrame contacts = RumbleCollisionFrame(),
                         RumbleGameState state = kRumbleDriving) {
  RumbleUG2Car car = {};
  car.driverType   = 1;
  car.velocity[0]  = speed;
  car.speed        = speed;
  car.gear         = 4;

  RumbleDetectorInput in = {};
  in.time                = time;
  in.car                 = car;
  in.snapshot            = RumbleMakeCarSnapshot(state, car);
  in.collisions          = contacts;
  return in;
}

// the contacts of one tick: a single hit (in the game's impact-input units) against `kind` at `time`
RumbleCollisionFrame Hit(double time, RumbleHitKind kind, float input, float slide = 0.0f) {
  RumbleCollisionFrame f = {};
  f.contacts             = 1;
  f.time                 = time;
  f.hitInput             = input;
  f.hitKind              = kind;
  f.slideSpeed           = slide;
  return f;
}

}  // namespace

TEST_CASE("a contact's impact input is the impulse times the game's mass factor") {
  RumbleCollisionFrame f = {};
  RumbleContactReading c = Contact(kRumbleBodyTrack, 0.0f, 0.0f, 1.5f);
  c.impulse[0]           = 3.0f;
  c.impulse[1]           = 4.0f;
  RumbleAddContact(f, c, 1.0);
  CHECK(f.contacts == 1);
  CHECK(f.time == 1.0);
  // |(3,4,0)| = 5, times 1.3 / 1.5
  CHECK(f.hitInput == doctest::Approx(4.3333f));
  CHECK(f.hitKind == kRumbleHitWall);
}

TEST_CASE("a world object's hit counts ten times, as in the game's own rumble") {
  RumbleCollisionFrame f = {};
  RumbleAddContact(f, Contact(kRumbleBodyObject, 0.5f), 1.0);
  CHECK(f.hitInput == doctest::Approx(5.0f));
  CHECK(f.hitKind == kRumbleHitObject);
}

TEST_CASE("a heavy car's hit is scaled down, a light one's is not scaled up") {
  RumbleCollisionFrame heavy = {}, light = {};
  RumbleAddContact(heavy, Contact(kRumbleBodyCar, 6.0f, 0.0f, 2.6f), 1.0);
  RumbleAddContact(light, Contact(kRumbleBodyCar, 6.0f, 0.0f, 1.0f), 1.0);
  CHECK(heavy.hitInput == doctest::Approx(3.0f));
  CHECK(light.hitInput == doctest::Approx(6.0f));
  CHECK(heavy.hitKind == kRumbleHitCar);
}

TEST_CASE("the frame keeps the strongest hit and what it was against") {
  RumbleCollisionFrame f = {};
  RumbleAddContact(f, Contact(kRumbleBodyTrack, 3.0f), 1.0);
  RumbleAddContact(f, Contact(kRumbleBodyCar, 7.0f), 1.001);
  RumbleAddContact(f, Contact(kRumbleBodyTrack, 2.0f), 1.002);
  CHECK(f.contacts == 3);
  CHECK(f.time == 1.002);
  CHECK(f.hitInput == doctest::Approx(7.0f));
  CHECK(f.hitKind == kRumbleHitCar);
}

TEST_CASE("sliding along a wall, a car or an object is a scrape; the chassis on the ground is not") {
  RumbleCollisionFrame wall = {}, car = {}, object = {}, ground = {};
  RumbleAddContact(wall, Contact(kRumbleBodyTrack, 0.2f, 12.0f, 1.3f, 0.05f), 1.0);
  RumbleAddContact(car, Contact(kRumbleBodyCar, 0.2f, 8.0f), 1.0);
  RumbleAddContact(object, Contact(kRumbleBodyObject, 0.01f, 5.0f), 1.0);
  RumbleAddContact(ground, Contact(kRumbleBodyTrack, 0.2f, 20.0f, 1.3f, 0.98f), 1.0);
  CHECK(wall.slideSpeed == 12.0f);
  CHECK(car.slideSpeed == 8.0f);
  CHECK(object.slideSpeed == 5.0f);
  CHECK(ground.slideSpeed == 0.0f);
  CHECK(ground.hitKind == kRumbleHitGround);
  CHECK(ground.contacts == 1);
}

TEST_CASE("the frame keeps the fastest slide") {
  RumbleCollisionFrame f = {};
  RumbleAddContact(f, Contact(kRumbleBodyTrack, 0.2f, 12.0f), 1.0);
  RumbleAddContact(f, Contact(kRumbleBodyTrack, 0.2f, 9.0f), 1.0);
  CHECK(f.slideSpeed == 12.0f);
}

TEST_CASE("a polygon tilted like a ramp face or a kerb side counts as a wall, a near-flat one as ground") {
  CHECK(RumbleClassifyContact(kRumbleBodyTrack, 0.5f) == kRumbleHitWall);
  CHECK(RumbleClassifyContact(kRumbleBodyTrack, -0.69f) == kRumbleHitWall);
  CHECK(RumbleClassifyContact(kRumbleBodyTrack, -0.9f) == kRumbleHitGround);
  CHECK(RumbleClassifyContact(2, 0.0f) == kRumbleHitOther);
}

// --- the detector ---

TEST_CASE("a wall hit is an impact even when the speed hardly drops") {
  RumbleDetectorState d;
  RumbleDetectEvents(d, Tick(0.0, 30.0f));
  CHECK(RumbleDetectEvents(d, Tick(TICK, 29.0f, Hit(TICK - 0.005, kRumbleHitWall, 6.0f))).impact > 0.0f);
}

TEST_CASE("a car hit is an impact") {
  RumbleDetectorState d;
  RumbleDetectEvents(d, Tick(0.0, 30.0f));
  CHECK(RumbleDetectEvents(d, Tick(TICK, 31.0f, Hit(TICK, kRumbleHitCar, 6.0f))).impact > 0.0f);
}

TEST_CASE("impacts grow with the game's impact input: none below 2, light from 2, full from 11") {
  auto impactFor = [](float input) {
    RumbleDetectorState d;
    RumbleDetectEvents(d, Tick(0.0, 30.0f));
    return RumbleDetectEvents(d, Tick(TICK, 30.0f, Hit(TICK, kRumbleHitWall, input))).impact;
  };
  CHECK(impactFor(1.9f) == 0.0f);
  CHECK(impactFor(2.0f) > 0.0f);
  CHECK(impactFor(4.0f) > impactFor(2.0f));
  CHECK(impactFor(6.5f) > impactFor(4.0f));
  CHECK(impactFor(11.0f) > impactFor(6.5f));
  CHECK(impactFor(11.0f) == doctest::Approx(1.0f));
  CHECK(impactFor(40.0f) == impactFor(11.0f));
}

TEST_CASE("a knocked-over object is an impact") {
  RumbleDetectorState d;
  RumbleDetectEvents(d, Tick(0.0, 30.0f));
  CHECK(RumbleDetectEvents(d, Tick(TICK, 30.0f, Hit(TICK, kRumbleHitObject, 4.0f))).impact > 0.0f);
}

TEST_CASE("the chassis hitting the ground is left to the landing detector") {
  RumbleDetectorState d;
  RumbleDetectEvents(d, Tick(0.0, 30.0f));
  CHECK(RumbleDetectEvents(d, Tick(TICK, 30.0f, Hit(TICK, kRumbleHitGround, 9.0f))).impact == 0.0f);
}

TEST_CASE("sliding along a barrier is a scrape, not an impact") {
  RumbleDetectorState d;
  RumbleDetectEvents(d, Tick(0.0, 30.0f));
  RumbleEvents e = RumbleDetectEvents(d, Tick(TICK, 29.5f, Hit(TICK, kRumbleHitWall, 0.4f, 12.0f)));
  CHECK(e.scrapeSpeed == 12.0f);
  CHECK(e.impact == 0.0f);
}

TEST_CASE("a hard glancing hit is both an impact and a scrape") {
  RumbleDetectorState d;
  RumbleDetectEvents(d, Tick(0.0, 30.0f));
  RumbleEvents e = RumbleDetectEvents(d, Tick(TICK, 26.0f, Hit(TICK, kRumbleHitWall, 5.0f, 15.0f)));
  CHECK(e.impact > 0.0f);
  CHECK(e.scrapeSpeed == 15.0f);
}

TEST_CASE("without contacts, a speed drop is still an impact (the fallback)") {
  RumbleDetectorState d;
  RumbleDetectEvents(d, Tick(0.0, 30.0f));
  CHECK(RumbleDetectEvents(d, Tick(TICK, 20.0f)).impact > 0.0f);
}

TEST_CASE("when contacts arrive, they decide the impact, not the speed drop") {
  RumbleDetectorState d;
  RumbleDetectEvents(d, Tick(0.0, 30.0f));
  // a scrape that also cost 5 m/s: the contacts say it was light
  CHECK(RumbleDetectEvents(d, Tick(TICK, 25.0f, Hit(TICK, kRumbleHitWall, 0.5f, 10.0f))).impact == 0.0f);
}

TEST_CASE("a speed drop on the tick after a contact still belongs to that contact") {
  RumbleDetectorState d;
  RumbleDetectEvents(d, Tick(0.0, 30.0f));
  RumbleDetectEvents(d, Tick(TICK, 30.0f, Hit(TICK, kRumbleHitWall, 0.5f, 10.0f)));
  CHECK(RumbleDetectEvents(d, Tick(2 * TICK, 24.0f)).impact == 0.0f);
}

TEST_CASE("a speed drop long after the last contact falls back to the speed-drop rule again") {
  RumbleDetectorState d;
  RumbleDetectEvents(d, Tick(0.0, 30.0f));
  RumbleDetectEvents(d, Tick(TICK, 30.0f, Hit(TICK, kRumbleHitWall, 0.5f, 10.0f)));
  RumbleDetectEvents(d, Tick(0.5, 30.0f));
  CHECK(RumbleDetectEvents(d, Tick(0.5 + TICK, 20.0f)).impact > 0.0f);
}

TEST_CASE("contacts older than the tick gap, kept over a pause, are ignored") {
  RumbleDetectorState d;
  RumbleDetectEvents(d, Tick(10.0, 30.0f));
  CHECK(RumbleDetectEvents(d, Tick(10.0 + TICK, 30.0f, Hit(2.0, kRumbleHitWall, 9.0f, 12.0f))).impact == 0.0f);
  CHECK(RumbleDetectEvents(d, Tick(10.0 + 2 * TICK, 30.0f, Hit(2.0, kRumbleHitWall, 9.0f, 12.0f))).scrapeSpeed ==
        0.0f);
}

TEST_CASE("a second hit within 0.15 s is not another impact, one after it is") {
  RumbleDetectorState d;
  RumbleDetectEvents(d, Tick(0.0, 30.0f));
  REQUIRE(RumbleDetectEvents(d, Tick(TICK, 30.0f, Hit(TICK, kRumbleHitWall, 6.0f))).impact > 0.0f);
  CHECK(RumbleDetectEvents(d, Tick(0.10, 30.0f, Hit(0.10, kRumbleHitCar, 6.0f))).impact == 0.0f);
  CHECK(RumbleDetectEvents(d, Tick(0.17, 30.0f, Hit(0.17, kRumbleHitCar, 6.0f))).impact > 0.0f);
}

TEST_CASE("no collision impact or scrape outside a live race") {
  RumbleDetectorState d;
  RumbleDetectEvents(d, Tick(0.0, 0.0f, RumbleCollisionFrame(), kRumbleCountdown));
  RumbleEvents e =
      RumbleDetectEvents(d, Tick(TICK, 0.0f, Hit(TICK, kRumbleHitCar, 9.0f, 5.0f), kRumbleCountdown));
  CHECK(e.impact == 0.0f);
  CHECK(e.scrapeSpeed == 0.0f);
  e = RumbleDetectEvents(d, Tick(2 * TICK, 0.0f, Hit(2 * TICK, kRumbleHitCar, 9.0f, 5.0f), kRumbleReplay));
  CHECK(e.impact == 0.0f);
}

// --- the hook on CollisionEvent::Accumulate ---

namespace {

// speed2.exe v1.2 US at 0x5a9620: push ebp / mov ebp,esp / and esp,-16 / sub esp,0x34 / push ebx / push esi
const unsigned char kStockAccumulate[] = {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF0, 0x83, 0xEC, 0x34, 0x53, 0x56};

}  // namespace

TEST_CASE("the stock v1.2 Accumulate prologue matches; other code, a jump or too few bytes don't") {
  CHECK(RumbleCheckPrologue(kRumbleCollisionHook, kStockAccumulate, sizeof(kStockAccumulate)) == kPrologueMatch);
  const unsigned char tickFrame[] = {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF0, 0x83, 0xEC, 0x24};
  const unsigned char relJmp[]    = {0xE9, 0x10, 0x20, 0x30, 0x40, 0xF0, 0x83, 0xEC, 0x34};
  CHECK(RumbleCheckPrologue(kRumbleCollisionHook, tickFrame, sizeof(tickFrame)) == kPrologueUnknown);
  CHECK(RumbleCheckPrologue(kRumbleCollisionHook, relJmp, sizeof(relJmp)) == kPrologueHooked);
  CHECK(RumbleCheckPrologue(kRumbleCollisionHook, kStockAccumulate, 8) == kPrologueUnreadable);
  CHECK(RumbleCheckPrologue(kRumbleCollisionHook, NULL, 9) == kPrologueUnreadable);
}

TEST_CASE("the collision hook's log line says what it found") {
  CHECK(RumbleDescribeCollisionPrologue(kStockAccumulate, sizeof(kStockAccumulate)) ==
        "collision events: 0x5a9620 matches speed2.exe v1.2 US");
  const unsigned char relJmp[] = {0xE9, 0x10, 0x20, 0x30, 0x40, 0xF0, 0x83, 0xEC, 0x34};
  CHECK(RumbleDescribeCollisionPrologue(relJmp, sizeof(relJmp)) ==
        "collision events: not hooked, 0x5a9620 is already patched by another mod "
        "(found E9 10 20 30 40 F0 83 EC 34, expected 55 8B EC 83 E4 F0 83 EC 34); impacts use the speed-drop rule");
  CHECK(RumbleDescribeCollisionPrologue(NULL, 0) ==
        "collision events: not hooked, 0x5a9620 is not readable; impacts use the speed-drop rule");
  const unsigned char zeros[9] = {};
  CHECK(RumbleDescribeCollisionPrologue(zeros, sizeof(zeros)) ==
        "collision events: not hooked, unknown code at 0x5a9620 "
        "(found 00 00 00 00 00 00 00 00 00, expected 55 8B EC 83 E4 F0 83 EC 34); impacts use the speed-drop rule");
}

TEST_CASE("the collision patch jumps to the detour and the trampoline resumes after the stolen prologue") {
  unsigned char patch[RUMBLE_HOOK_MAX_BYTES];
  RumbleBuildPatch(kRumbleCollisionHook, 0x10001000, patch);
  // 0x10001000 - (0x5a9620 + 5) = 0x0FA579DB
  const unsigned char expectedPatch[] = {0xE9, 0xDB, 0x79, 0xA5, 0x0F, 0x90};
  CHECK(kRumbleCollisionHook.stolenBytes == sizeof(expectedPatch));
  CHECK(RumbleHexBytes(patch, sizeof(expectedPatch)) == RumbleHexBytes(expectedPatch, sizeof(expectedPatch)));

  unsigned char tramp[RUMBLE_HOOK_MAX_BYTES + RUMBLE_JMP_BYTES];
  RumbleBuildTrampoline(kRumbleCollisionHook, 0x10000000, tramp);
  // the 6 stolen bytes, then jmp 0x5a9626: 0x5a9626 - (0x10000006 + 5) = 0xF05A961B
  const unsigned char expectedTramp[] = {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF0, 0xE9, 0x1B, 0x96, 0x5A, 0xF0};
  CHECK(RumbleTrampolineBytes(kRumbleCollisionHook) == sizeof(expectedTramp));
  CHECK(RumbleHexBytes(tramp, sizeof(expectedTramp)) == RumbleHexBytes(expectedTramp, sizeof(expectedTramp)));
}

// --- telemetry ---

TEST_CASE("the telemetry logs the tick's contacts right after the events: count, strongest input, kind, fastest slide") {
  CHECK(RumbleTelemetryHeader().find(",shiftCue,contacts,hitInput,hitKind,slide,") != std::string::npos);

  RumbleUG2Sample s     = {};
  s.carRead             = true;
  s.collisions          = Hit(1.0, kRumbleHitWall, 6.5f, 12.0f);
  s.collisions.contacts = 2;
  CHECK(RumbleTelemetryLine(s).find(",none,2,6.500,wall,12.000,") != std::string::npos);

  s.carRead    = false;
  s.collisions = RumbleCollisionFrame();
  CHECK(RumbleTelemetryLine(s).find(",none,0,0.000,-,0.000,") != std::string::npos);
}

TEST_CASE("each hit kind has its own name in the log") {
  CHECK(std::string(RumbleHitKindName(kRumbleHitNone)) == "-");
  CHECK(std::string(RumbleHitKindName(kRumbleHitWall)) == "wall");
  CHECK(std::string(RumbleHitKindName(kRumbleHitCar)) == "car");
  CHECK(std::string(RumbleHitKindName(kRumbleHitObject)) == "object");
  CHECK(std::string(RumbleHitKindName(kRumbleHitGround)) == "ground");
  CHECK(std::string(RumbleHitKindName(kRumbleHitOther)) == "other");
}
