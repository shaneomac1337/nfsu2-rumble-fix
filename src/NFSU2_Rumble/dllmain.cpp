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

#include "RumbleConfig.h"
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

// The game-side tick: runs on the game thread before the original 0x406460. Ticket 04 reads the car snapshot here
// (dedupe the type-2 double call per frame) and later tickets feed it to the detectors and a RumbleDevice.
void OnTick(void* steering, float input, int device) {
  (void)steering;
  (void)input;
  if (!gTickSeen) {
    gTickSeen = true;
    Log("first tick: device " + std::to_string(device));
  }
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
}

}  // namespace

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
  if (reason == DLL_PROCESS_ATTACH) {
    DisableThreadLibraryCalls(module);
    Init(module);
  } else if (reason == DLL_PROCESS_DETACH && gHooked) {
    // don't leave the motors running after the game exits
    RumbleStopAllPads(gBackend, gSettings, true);
  }
  return TRUE;
}
