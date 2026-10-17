/*
// clang-format off
//
//    MIT License
//    NFSU2 Rumble: controller rumble for Need for Speed: Underground 2 (PC v1.2 US)
//    Rumble: Copyright (c) 2026 Martin Penkava
//
//    UG2 addresses and names: troikoss/nfsu2-re @ 1087484 (MIT), https://github.com/troikoss/nfsu2-re
//    Vendored libraries (src/inc), copied from shaneomac1337/NFS-XtendedInput @ b5aa64c src/inc:
//      injector (zlib, LINK/2012), mINI 0.9.14 (MIT, Danijel Durakovic)
//
// clang-format on
*/

// Entry point. On load: read [Rumble] from NFSU2_Rumble.ini next to the ASI, and with Enabled = 1 hook the tick.
// Every outcome is one line in NFSU2_Rumble.log (named after the ASI) next to it. No message boxes.

#include <stdio.h>

#include "CarReader.h"
#include "RumbleConfig.h"
#include "RumbleGame.h"
#include "RumbleWin.h"
#include "TickHook.h"

namespace {

RumbleSettings   gSettings;
RumbleWinBackend gBackend;
std::string      gLogPath;  // <asi name>.log next to the ASI
bool             gHooked   = false;
bool             gTickSeen = false;

std::string ModulePath(HMODULE module) {
  char path[MAX_PATH] = {};
  GetModuleFileNameA(module, path, MAX_PATH);
  return path;
}

void Log(const std::string& line, bool truncate = false) {
  FILE* f = fopen(gLogPath.c_str(), truncate ? "w" : "a");
  if (!f) return;
  fprintf(f, "%s\n", line.c_str());
  fclose(f);
}

// Telemetry = 1: one CSV line per sampled tick in <asi name>_telemetry.csv, buffered and flushed twice a second.
class TelemetryLog {
 public:
  bool Open(const std::string& path) {
    file_ = fopen(path.c_str(), "w");
    if (!file_) return false;
    setvbuf(file_, NULL, _IOFBF, 64 * 1024);
    fprintf(file_, "%s\n", RumbleTelemetryHeader().c_str());
    fflush(file_);
    return true;
  }
  void Write(const RumbleUG2Sample& sample) {
    if (!file_) return;
    fprintf(file_, "%s\n", RumbleTelemetryLine(sample).c_str());
    if (RumbleTelemetryFlushDue(lastFlush_, sample.time)) {
      fflush(file_);
      lastFlush_ = sample.time;
    }
  }
  void Flush() {
    if (file_) fflush(file_);
  }

 private:
  FILE*  file_      = NULL;
  double lastFlush_ = 0.0;
};

TelemetryLog    gTelemetry;
bool            gTelemetryOn = false;
RumbleFrameGate gFrameGate;
bool            gFaultLogged = false;

void LogFaultOnce(const char* what) {
  if (gFaultLogged) return;
  gFaultLogged = true;
  Log(std::string("snapshot skipped: ") + what + " (logged once)");
}

// The game-side tick: runs on the game thread before the original 0x406460. Samples the player's car once per frame
// (a driver-type-2 car calls it twice) and logs it with Telemetry = 1.
void OnTick(void* steering, float input, int device) {
  (void)input;
  if (!gTickSeen) {
    gTickSeen = true;
    Log("first tick: device " + std::to_string(device));
  }

  RumbleUG2Sample sample = {};
  if (!RumbleReadGlobals(sample.globals, sample.frame)) {
    LogFaultOnce("game-state globals unreadable");
    return;
  }
  const void* car = RumbleReadPlayerCar(steering);
  if (!car || !gFrameGate.First(car, sample.frame)) return;

  sample.time    = RumbleGetTime();
  sample.device  = device;
  sample.state   = RumbleClassifyGameState(sample.globals);
  sample.carRead = RumbleReadCar(car, sample.car);
  if (!sample.carRead) LogFaultOnce("bad car pointer");

  if (gTelemetryOn) gTelemetry.Write(sample);

  // Tickets 06+ plug in here: on sample.carRead, RumbleMakeCarSnapshot(sample.state, sample.car) feeds the UG2
  // detectors, and the snapshot plus their RumbleEvents go to a RumbleDevice::Tick.
}

void Init(HMODULE module) {
  std::string asiPath = ModulePath(module);
  gLogPath            = RumbleLogPathFor(asiPath);
  gSettings           = RumbleLoadSettings(RumbleFileNextTo(asiPath, RUMBLE_INI_NAME));

  std::string config = std::string("NFSU2_Rumble: Enabled=") + (gSettings.enabled ? "1" : "0") +
                       " Telemetry=" + (gSettings.telemetry ? "1" : "0");
  if (!gSettings.enabled) {
    Log(config + ", nothing installed", true);
    return;
  }

  std::string result;
  gHooked = RumbleInstallTickHook(&OnTick, result);
  Log(config + ", " + result, true);

  if (gHooked && gSettings.telemetry) {
    std::string path = RumbleTelemetryPathFor(asiPath);
    gTelemetryOn     = gTelemetry.Open(path);
    Log((gTelemetryOn ? "telemetry: " : "telemetry: can't open ") + path);
  }
}

}  // namespace

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
  if (reason == DLL_PROCESS_ATTACH) {
    DisableThreadLibraryCalls(module);
    Init(module);
  } else if (reason == DLL_PROCESS_DETACH && gHooked) {
    // don't leave the motors running after the game exits
    RumbleStopAllPads(gBackend, gSettings, true);
    gTelemetry.Flush();
  }
  return TRUE;
}
