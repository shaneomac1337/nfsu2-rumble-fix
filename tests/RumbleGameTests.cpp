// Host-side tests for the UG2 game layer's pure decisions: which game state the raw globals mean, which tick of a
// frame gets the snapshot, how the raw car maps into the core's car snapshot, and what the telemetry log says. No game
// memory: the tests fill the raw structs the reader would.
// UG2 addresses and offsets: troikoss/nfsu2-re @ 1087484 (MIT), https://github.com/troikoss/nfsu2-re
#include "doctest.h"

#include "RumbleGame.h"

namespace {

// a live race frame: in game, game flow live, no replay, race stage RACING
RumbleUG2Globals Racing() {
  RumbleUG2Globals g = {};
  g.flowManager      = 6;
  g.hasGameFlow      = true;
  g.gameFlow         = 4;
  g.hasReplay        = true;
  g.replay           = 0;
  g.hasRaceStage     = true;
  g.raceStage        = 4;
  return g;
}

}  // namespace

TEST_CASE("a frame outside RACING is menus, whatever the other globals say") {
  RumbleUG2Globals g = Racing();
  g.flowManager      = 3;  // IN_FRONTEND: menus, garage, FE car preview
  CHECK(RumbleClassifyGameState(g) == kRumbleMenus);
  g.flowManager = 5;  // LOADING_TRACK
  CHECK(RumbleClassifyGameState(g) == kRumbleMenus);
}

TEST_CASE("in game but the game flow is not live means paused, including a missing game-flow object") {
  RumbleUG2Globals g = Racing();
  g.gameFlow         = 6;  // pause or in-game menu
  CHECK(RumbleClassifyGameState(g) == kRumblePaused);
  g.hasGameFlow = false;  // *0x8900D8 is null
  g.gameFlow    = 0;
  CHECK(RumbleClassifyGameState(g) == kRumblePaused);
}

TEST_CASE("live game flow with a replay frame playing is replay") {
  RumbleUG2Globals g = Racing();
  g.replay           = 1;
  CHECK(RumbleClassifyGameState(g) == kRumbleReplay);
  g.hasReplay = false;  // no replay object
  CHECK(RumbleClassifyGameState(g) == kRumbleDriving);
}

TEST_CASE("the fly-by and pre-race stages are the intro, only the countdown stage is countdown") {
  RumbleUG2Globals g = Racing();
  g.raceStage        = 1;  // FLYBY
  CHECK(RumbleClassifyGameState(g) == kRumbleIntro);
  g.raceStage = 2;  // PRERACE
  CHECK(RumbleClassifyGameState(g) == kRumbleIntro);
  g.raceStage = 3;  // COUNTDOWN
  CHECK(RumbleClassifyGameState(g) == kRumbleCountdown);
}

TEST_CASE("a car the player isn't driving (driver type 2, the AI wrapping the human input) is autopilot") {
  RumbleUG2Car human = {}, autopilot = {};
  human.driverType     = 1;
  autopilot.driverType = 2;
  CHECK(RumbleClassifyDriver(kRumbleDriving, human) == kRumbleDriving);
  CHECK(RumbleClassifyDriver(kRumbleCountdown, human) == kRumbleCountdown);
  CHECK(RumbleClassifyDriver(kRumbleDriving, autopilot) == kRumbleAutopilot);
  CHECK(RumbleClassifyDriver(kRumbleCountdown, autopilot) == kRumbleAutopilot);
  // a state that is already silent keeps its name
  CHECK(RumbleClassifyDriver(kRumblePaused, autopilot) == kRumblePaused);
  // in a drag race the game steers in type 2 while the player shifts: that is driving
  autopilot.dragRace = true;
  CHECK(RumbleClassifyDriver(kRumbleDriving, autopilot) == kRumbleDriving);
  CHECK(RumbleClassifyDriver(kRumbleCountdown, autopilot) == kRumbleCountdown);
  autopilot.driverType = 3;
  CHECK(RumbleClassifyDriver(kRumbleDriving, autopilot) == kRumbleAutopilot);
  CHECK(RumbleClassifyDriver(kRumbleReplay, autopilot) == kRumbleReplay);
}

TEST_CASE("any other race stage, or none at all, is driving, so free roam drives") {
  RumbleUG2Globals g = Racing();
  g.raceStage        = 0;  // NONE: free roam is expected to look like this (unconfirmed)
  CHECK(RumbleClassifyGameState(g) == kRumbleDriving);
  g.raceStage = 7;
  CHECK(RumbleClassifyGameState(g) == kRumbleDriving);
  g.hasRaceStage = false;
  g.raceStage    = 0;
  CHECK(RumbleClassifyGameState(g) == kRumbleDriving);
}

TEST_CASE("pause wins over replay and countdown, and the front end wins over everything") {
  RumbleUG2Globals g = Racing();
  g.replay           = 1;
  g.raceStage        = 3;
  CHECK(RumbleClassifyGameState(g) == kRumbleReplay);
  g.gameFlow = 6;
  CHECK(RumbleClassifyGameState(g) == kRumblePaused);
  g.flowManager = 3;
  CHECK(RumbleClassifyGameState(g) == kRumbleMenus);
}

TEST_CASE("a driver-type-2 car ticks twice in a frame but is sampled once") {
  RumbleFrameGate gate;
  int             car = 0;
  CHECK(gate.First(&car, 100));
  CHECK_FALSE(gate.First(&car, 100));  // the second call, with input 0.0
  CHECK(gate.First(&car, 101));
  CHECK_FALSE(gate.First(&car, 101));
}

TEST_CASE("two human cars in one frame are each sampled") {
  RumbleFrameGate gate;
  int             p1 = 0, p2 = 0;
  CHECK(gate.First(&p1, 7));
  CHECK(gate.First(&p2, 7));
  CHECK_FALSE(gate.First(&p1, 7));
  CHECK_FALSE(gate.First(&p2, 7));
  CHECK(gate.First(&p1, 8));
}

TEST_CASE("a frame counter that resets or jumps back still samples") {
  RumbleFrameGate gate;
  int             car = 0;
  CHECK(gate.First(&car, 5000));
  CHECK(gate.First(&car, 0));  // new race: the counter restarted
}

namespace {

// a car doing 5 m/s in second gear on two known surface ids
RumbleUG2Car SecondGear() {
  RumbleUG2Car c = {};
  c.driverType   = 1;
  c.velocity[0]  = 3.0f;
  c.velocity[1]  = -4.0f;
  c.velocity[2]  = 0.0f;
  c.speed        = 4.9f;
  c.gear         = 3;  // 0 R, 1 N, 2 first, 3 second (HUD gear letters at 0x7F66A4)
  c.rpm          = 4500.0f;
  c.gas          = 0.75f;
  c.brake        = 0.25f;
  c.handBrake    = 1.0f;
  c.load[0]      = 0.1f;
  c.load[1]      = 0.2f;
  c.load[2]      = 0.3f;
  c.load[3]      = 0.4f;
  c.mass         = 1250.0f;
  c.surface[0]   = 13;
  c.surface[1]   = 8;
  return c;
}

}  // namespace

TEST_CASE("the snapshot speed is the length of the velocity vector, as the game's own jolt uses") {
  RumbleCarSnapshot s = RumbleMakeCarSnapshot(kRumbleDriving, SecondGear());
  CHECK(s.speed == doctest::Approx(5.0f));
}

TEST_CASE("the snapshot gear counts forward gears from 1, with neutral 0 and reverse -1") {
  RumbleUG2Car c = SecondGear();
  CHECK(RumbleMakeCarSnapshot(kRumbleDriving, c).gear == 2);
  c.gear = 1;
  CHECK(RumbleMakeCarSnapshot(kRumbleDriving, c).gear == 0);
  c.gear = 0;
  CHECK(RumbleMakeCarSnapshot(kRumbleDriving, c).gear == -1);
}

TEST_CASE("the snapshot carries the state, pedals, rpm and the four wheel loads") {
  RumbleCarSnapshot s = RumbleMakeCarSnapshot(kRumbleCountdown, SecondGear());
  CHECK(s.state == kRumbleCountdown);
  CHECK(s.rpm == doctest::Approx(4500.0f));
  CHECK(s.gas == doctest::Approx(0.75f));
  CHECK(s.brake == doctest::Approx(0.25f));
  CHECK(s.handBrake == doctest::Approx(1.0f));
  REQUIRE(s.nWheels == 4);
}

TEST_CASE("the snapshot's wheel loads are shares of the car's weight, mass x 9.8 (bodyGravity 0x7FBEF0)") {
  RumbleUG2Car c = SecondGear();
  c.mass         = 1.25f;
  // a car at rest on flat ground: each wheel carries a quarter of 1.25 x 9.8 = 12.25
  for (int i = 0; i < 4; i++) c.load[i] = 3.0625f;
  RumbleCarSnapshot s = RumbleMakeCarSnapshot(kRumbleDriving, c);
  for (int i = 0; i < 4; i++) CHECK(s.load[i] == doctest::Approx(0.25f));
  c.load[0] = 24.5f;  // a landing on one wheel: two car weights
  c.load[3] = 0.0f;   // a wheel in the air carries nothing
  s         = RumbleMakeCarSnapshot(kRumbleDriving, c);
  CHECK(s.load[0] == doctest::Approx(2.0f));
  CHECK(s.load[3] == doctest::Approx(0.0f));
}

TEST_CASE("without a mass the snapshot has no wheel loads, rather than a division by zero") {
  RumbleUG2Car c = SecondGear();
  c.mass         = 0.0f;
  RumbleCarSnapshot s = RumbleMakeCarSnapshot(kRumbleDriving, c);
  for (int i = 0; i < 4; i++) CHECK(s.load[i] == 0.0f);
}

TEST_CASE("the snapshot maps the front surface id onto wheels 0-1 and the rear one onto 2-3") {
  RumbleCarSnapshot s = RumbleMakeCarSnapshot(kRumbleDriving, SecondGear());  // 13 PUDDLE, 8 DIRT
  CHECK(s.surface[0] == kSurfaceWater);
  CHECK(s.surface[1] == kSurfaceWater);
  CHECK(s.surface[2] == kSurfaceOffroad);
  CHECK(s.surface[3] == kSurfaceOffroad);
  for (int i = 0; i < 4; i++) CHECK_FALSE(s.onGround[i]);  // a surface id alone is no contact: the ground bytes are 0
  CHECK_FALSE(s.nosEngaged);
}

// --- NOS (ticket 09) ---

TEST_CASE("the snapshot shows NOS engaged while a nitrous burn's start tick is set") {
  RumbleUG2Car c = SecondGear();
  c.nosStart     = 123456;
  CHECK(RumbleMakeCarSnapshot(kRumbleDriving, c).nosEngaged);
}

TEST_CASE("no start tick, or the unset tick 0x7fffffff, is NOS off") {
  RumbleUG2Car c = SecondGear();
  c.nosStart     = 0;
  CHECK_FALSE(RumbleMakeCarSnapshot(kRumbleDriving, c).nosEngaged);
  c.nosStart = 0x7fffffff;
  CHECK_FALSE(RumbleMakeCarSnapshot(kRumbleDriving, c).nosEngaged);
}

TEST_CASE("the cornering share is how much of the car's weight moved across, 0+3 against 1+2, whichever way") {
  RumbleUG2Car c = SecondGear();
  c.mass         = 1400.0f;
  float w        = c.mass * 9.8f;
  for (int i = 0; i < 4; i++) c.load[i] = 0.25f * w;
  CHECK(RumbleMakeCarSnapshot(kRumbleDriving, c).cornering == doctest::Approx(0.0f));
  c.load[0] = c.load[3] = 0.375f * w;  // three quarters of the weight on one side
  c.load[1] = c.load[2] = 0.125f * w;
  CHECK(RumbleMakeCarSnapshot(kRumbleDriving, c).cornering == doctest::Approx(0.5f));
  c.load[1] = c.load[2] = 0.375f * w;  // the other way
  c.load[0] = c.load[3] = 0.125f * w;
  CHECK(RumbleMakeCarSnapshot(kRumbleDriving, c).cornering == doctest::Approx(0.5f));
  c.load[0] = c.load[1] = 0.375f * w;  // front-heavy (0+1 against 2+3) is braking, not cornering
  c.load[2] = c.load[3] = 0.125f * w;
  CHECK(RumbleMakeCarSnapshot(kRumbleDriving, c).cornering == doctest::Approx(0.0f));
  for (int i = 0; i < 4; i++) c.load[i] = 0.0f;  // in the air
  c.load[0] = 0.01f * w;
  CHECK(RumbleMakeCarSnapshot(kRumbleDriving, c).cornering == 0.0f);
}

TEST_CASE("a surface id of 0 is no surface and an unknown id is tarmac; contact comes from the ground bytes") {
  RumbleUG2Car c = SecondGear();
  c.surface[0]   = 0;
  c.surface[1]   = 99;
  c.ground[0]    = 1;
  c.ground[2]    = 0;
  RumbleCarSnapshot s = RumbleMakeCarSnapshot(kRumbleDriving, c);
  CHECK(s.surface[0] == -1);
  CHECK(s.onGround[0]);
  CHECK(s.surface[2] == kSurfaceTarmac);
  CHECK_FALSE(s.onGround[2]);
}

TEST_CASE("the tarmac variants each have their own class: wet road, concrete (sidewalk, bridge) and metal") {
  CHECK(RumbleUG2SurfaceClassOf(1) == kSurfaceTarmac);
  CHECK(RumbleUG2SurfaceClassOf(2) == kSurfaceWetRoad);
  CHECK(RumbleUG2SurfaceClassOf(7) == kSurfaceConcrete);
  CHECK(RumbleUG2SurfaceClassOf(16) == kSurfaceConcrete);
  CHECK(RumbleUG2SurfaceClassOf(26) == kSurfaceMetal);
}

namespace {

int Columns(const std::string& line) {
  int n = 1;
  for (char c : line) n += c == ',';
  return n;
}

RumbleUG2Sample RacingSample() {
  RumbleUG2Sample s    = {};
  s.time               = 12.5;
  s.frame              = 4711;
  s.device             = 0;
  s.globals            = Racing();
  s.state              = RumbleClassifyGameState(s.globals);
  s.carRead            = true;
  s.car                = SecondGear();
  s.car.surfaceFlag[1] = 1;
  s.focused            = true;
  return s;
}

}  // namespace

TEST_CASE("the telemetry header names every column, in the order of the lines") {
  CHECK(RumbleTelemetryHeader() ==
        "time,frame,device,state,flow,gameFlow,replay,raceStage,dragRace,shiftBonus,gearGrind,"
        "driverType,speed,speed42C,vx,vy,vz,gear,pendingShift,"
        "rpm,gas,brake,handBrake,load0,load1,load2,load3,mass,surface0,surface1,surfaceFlag0,surfaceFlag1,nosEngaged,nosStart,"
        "nosLeft,focused,impact,landing,bump,bumpStrength,scrapeSpeed,gearShift,nosEngage,shiftCue"
        ",contacts,hitInput,hitKind,slide"
        ",ground0,ground1,ground2,ground3,slip0,slip1,slip2,slip3,skid0,skid1,skid2,skid3"
        ",outHeavy,outLight,outLT,outRT,outPath");
}

TEST_CASE("a telemetry line shows the tick, the state with its raw globals and the raw car") {
  CHECK(RumbleTelemetryLine(RacingSample()) ==
        "12.500,4711,0,driving,6,4,0,4,0,0.000,0,1,5.000,4.900,3.000,-4.000,0.000,3,0,"
        "4500.0,0.750,0.250,1.000,0.100,0.200,0.300,0.400,1250.0,13,8,0,1,0,0,0,1,0.000,0.000,0,0.000,0.000,0,0,none"
        ",0,0.000,-,0.000"
        ",0,0,0,0,0.000,0.000,0.000,0.000,0.000,0.000,0.000,0.000"
        ",0,0,0,0,xinput");
}

TEST_CASE("the drag shift-timing state follows the globals, blank when the car wasn't read") {
  RumbleUG2Sample s = RacingSample();
  s.car.dragRace    = true;
  s.car.shiftBonus  = 0.85f;
  s.car.gearGrind   = true;
  CHECK(RumbleTelemetryLine(s).find("12.500,4711,0,driving,6,4,0,4,1,0.850,1,1,") == 0);
  s.carRead        = false;
  std::string line = RumbleTelemetryLine(s);
  CHECK(line.find("12.500,4711,0,driving,6,4,0,4,,,,") == 0);
  CHECK(Columns(line) == Columns(RumbleTelemetryHeader()));
}

TEST_CASE("a telemetry line shows whether NOS is burning, with its raw start tick and the capacity left") {
  RumbleUG2Sample s = RacingSample();
  s.car.nosStart    = 90000;
  s.car.nosLeft     = 2400;
  CHECK(RumbleTelemetryLine(s).find(",13,8,0,1,1,90000,2400,1,") != std::string::npos);
  CHECK(Columns(RumbleTelemetryLine(s)) == Columns(RumbleTelemetryHeader()));
}

TEST_CASE("each game state has its own name in the log") {
  RumbleUG2Sample s        = RacingSample();
  const char*     names[]  = {"menus", "paused", "replay", "intro", "autopilot", "countdown", "driving"};
  RumbleGameState states[] = {kRumbleMenus,     kRumblePaused,    kRumbleReplay, kRumbleIntro,
                              kRumbleAutopilot, kRumbleCountdown, kRumbleDriving};
  for (int i = 0; i < 7; i++) {
    s.state          = states[i];
    std::string line = RumbleTelemetryLine(s);
    CHECK(line.find(std::string(",") + names[i] + ",") != std::string::npos);
  }
}

TEST_CASE("a null global pointer logs as -, so it can't be mistaken for a value") {
  RumbleUG2Sample s      = RacingSample();
  s.globals.hasGameFlow  = false;
  s.globals.hasReplay    = false;
  s.globals.hasRaceStage = false;
  CHECK(RumbleTelemetryLine(s).find(",6,-,-,-,") != std::string::npos);
}

TEST_CASE("a skipped snapshot keeps the tick and state but leaves the car columns empty") {
  RumbleUG2Sample s = RacingSample();
  s.carRead         = false;
  std::string line  = RumbleTelemetryLine(s);
  CHECK(Columns(line) == Columns(RumbleTelemetryHeader()));
  CHECK(line.find("12.500,4711,0,driving,6,4,0,4,") == 0);
  CHECK(line.find("4500") == std::string::npos);
}

TEST_CASE("the log is flushed at least twice a second, so a crash loses at most half a second") {
  CHECK_FALSE(RumbleTelemetryFlushDue(10.0, 10.2));
  CHECK(RumbleTelemetryFlushDue(10.0, 10.5));
  CHECK(RumbleTelemetryFlushDue(10.0, 13.0));
  CHECK(RumbleTelemetryFlushDue(10.0, 2.0));  // the clock went back: flush rather than wait
}

TEST_CASE("a telemetry line ends with the focus and the tick's detected events") {
  RumbleUG2Sample s     = RacingSample();
  s.focused             = false;
  s.events.impact       = 0.5f;
  s.events.landing      = 0.25f;
  s.events.bump         = true;
  s.events.bumpStrength = 0.75f;
  s.events.scrapeSpeed  = 3.0f;
  s.events.gearShift    = true;
  s.events.nosEngage    = true;
  s.events.shiftCue     = kShiftCueMiss;
  std::string line      = RumbleTelemetryLine(s);
  std::string tail      = ",0,0.500,0.250,1,0.750,3.000,1,1,miss";
  CHECK(line.find(tail + ",") != std::string::npos);  // the tyre columns follow the events
}

TEST_CASE("a skipped snapshot still logs the focus and the (empty) events") {
  RumbleUG2Sample s = RacingSample();
  s.carRead         = false;
  std::string line  = RumbleTelemetryLine(s);
  std::string tail  = ",1,0.000,0.000,0,0.000,0.000,0,0,none";
  CHECK(line.find(tail + ",") != std::string::npos);
}

TEST_CASE("every line has as many columns as the header") {
  CHECK(Columns(RumbleTelemetryLine(RacingSample())) == Columns(RumbleTelemetryHeader()));
}

TEST_CASE("a telemetry line ends with the levels the pad was left at, in percent, and the output path") {
  RumbleUG2Sample s  = RacingSample();
  s.sent             = {65535 * 30 / 100, 65535 * 7 / 100, 0, 65535 * 12 / 100};
  s.sentTriggers     = true;
  std::string line   = RumbleTelemetryLine(s);
  std::string tail   = ",30,7,0,12,triggers";
  CHECK(line.substr(line.size() - tail.size()) == tail);
  s.carRead = false;
  line      = RumbleTelemetryLine(s);
  CHECK(line.substr(line.size() - tail.size()) == tail);
  CHECK(Columns(line) == Columns(RumbleTelemetryHeader()));
}

TEST_CASE("a level the pad may still hold but that isn't known (waiting for a resend) logs as -, not as 0") {
  RumbleUG2Sample s = RacingSample();
  s.sent            = {-1, -1, 0, 0};
  std::string line  = RumbleTelemetryLine(s);
  std::string tail  = ",-,-,0,0,xinput";
  CHECK(line.substr(line.size() - tail.size()) == tail);
}
