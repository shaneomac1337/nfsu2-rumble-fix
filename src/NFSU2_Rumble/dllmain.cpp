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
// Each sampled tick goes through RumblePlayer (detectors, core, XInput or Windows.Gaming.Input) to the pad; a watchdog thread stops the
// motors when the ticks stop or the game loses focus (stop cases: RumblePlayer.h).

#include <stdio.h>

#include "CarReader.h"
#include "CollisionHook.h"
#include "RumbleConfig.h"
#include "RumbleGame.h"
#include "RumblePlayer.h"
#include "RumbleWin.h"
#include "TickHook.h"

namespace {

RumbleSettings gSettings;
int            gPadSetting = 0;  // [Rumble] Pad: 0-3, or RUMBLE_PAD_LAST_ACTIVE
std::string    gLogPath;  // <asi name>.log next to the ASI

void Log(const std::string& line, bool truncate = false);

// Trigger rumble (ticket 11): RumbleWinBackend, plus one log line whenever the trigger path's answer changes
// (Windows.Gaming.Input missing, the gamepad count, Steam's virtual pad), so the auto-mode fallback can be checked
// from the log. Only called under gLock, or from DLL detach.
class LoggedBackend : public RumbleBackend {
 public:
  bool SetMotors(int pad, int left, int right) override { return win_.SetMotors(pad, left, right); }

  bool QueryTriggerPads(double now, int& count, bool& steamPad) override {
    bool available = win_.QueryTriggerPads(now, count, steamPad);
    int  key       = available ? count * 2 + (steamPad ? 1 : 0) : -1;
    if (key != lastKey_) {
      lastKey_ = key;
      if (!available)
        Log("trigger rumble: Windows.Gaming.Input unavailable, plain XInput rumble");
      else
        Log("trigger rumble: " + std::to_string(count) + " gamepad(s)" + (steamPad ? " incl. Steam's virtual pad" : "") + ", " +
            (RumbleUseTriggerPads(gSettings.impulseTriggers, count, steamPad) ? "motors and triggers through Windows.Gaming.Input"
                                                                              : "plain XInput rumble"));
    }
    return available;
  }

  void SetTriggerPads(double leftMotor, double rightMotor, double leftTrigger, double rightTrigger) override {
    win_.SetTriggerPads(leftMotor, rightMotor, leftTrigger, rightTrigger);
  }

 private:
  RumbleWinBackend win_;
  int              lastKey_ = -2;  // nothing logged yet
};

LoggedBackend gBackend;
bool             gHooked   = false;
bool             gTickSeen = false;

// The player's rumble. The game thread ticks it and the watchdog thread checks it, so both take gLock.
RumblePlayer     gPlayer(gBackend);
CRITICAL_SECTION gLock;
volatile LONG    gActivePad = 0;  // the last active pad, kept by the watchdog thread when Pad = -1
volatile LONG    gQuit      = 0;

volatile HWND gGameWindow = NULL;  // found by GameWindow, from either thread

BOOL CALLBACK FindGameWindow(HWND window, LPARAM found) {
  DWORD process = 0;
  GetWindowThreadProcessId(window, &process);
  if (process != GetCurrentProcessId() || !IsWindowVisible(window) || GetWindow(window, GW_OWNER)) return TRUE;
  *(HWND*)found = window;
  return FALSE;
}

// The game's main window: the topmost visible, unowned top-level window of this process, found once and kept while
// it stays a visible window. NULL until the game has created it.
HWND GameWindow() {
  HWND window = gGameWindow;
  if (window && IsWindow(window) && IsWindowVisible(window)) return window;
  window = NULL;
  EnumWindows(&FindGameWindow, (LPARAM)&window);
  gGameWindow = window;
  return window;
}

// The foreground window is the game window, or one it owns (alt-tab, a minimised game, a window on top all lose it).
// Before the game window exists: the foreground window belongs to the game's process.
bool GameHasFocus() {
  HWND foreground = GetForegroundWindow();
  if (!foreground) return false;
  HWND game = GameWindow();
  if (game) return GetAncestor(foreground, GA_ROOTOWNER) == game;
  DWORD process = 0;
  GetWindowThreadProcessId(foreground, &process);
  return process == GetCurrentProcessId();
}

int TickPad() { return gPadSetting >= 0 ? gPadSetting : (int)gActivePad; }

std::string ModulePath(HMODULE module) {
  char path[MAX_PATH] = {};
  GetModuleFileNameA(module, path, MAX_PATH);
  return path;
}

CRITICAL_SECTION gLogLock;  // the game thread and the watchdog thread both log

void Log(const std::string& line, bool truncate) {
  EnterCriticalSection(&gLogLock);
  FILE* f = fopen(gLogPath.c_str(), truncate ? "w" : "a");
  if (f) {
    fprintf(f, "%s\n", line.c_str());
    fclose(f);
  }
  LeaveCriticalSection(&gLogLock);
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

// gPlayer's work under gLock. These functions hold no C++ object with a destructor, so a fault inside the player
// (caught by the __except, no /EHa) skips no destructor and can't leave gLock held. After a fault the motors stop.
// Each returns false after a fault.

void StopAfterFault(double now) {  // under gLock
  __try {
    gPlayer.Stop(now, gSettings);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
  }
  __try {
    RumbleStopAllPads(gBackend, gSettings);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
  }
}

// fills the sample's events and what the pad was left at
bool TickPlayer(RumbleUG2Sample& sample, int pad) {
  bool ok = true;
  EnterCriticalSection(&gLock);
  __try {
    sample.events = gPlayer.Tick(sample, sample.focused, gSettings, pad);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    ok = false;
  }
  if (!ok) StopAfterFault(sample.time);
  sample.sent         = gPlayer.Sent();
  sample.sentTriggers = gPlayer.SentToTriggers();
  LeaveCriticalSection(&gLock);
  return ok;
}

bool WatchdogPlayer(double now, bool focused) {
  bool ok = true;
  EnterCriticalSection(&gLock);
  __try {
    gPlayer.Watchdog(now, focused, gSettings);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    ok = false;
  }
  if (!ok) StopAfterFault(now);
  LeaveCriticalSection(&gLock);
  return ok;
}

volatile LONG gPlayerFaultLogged = 0;

void LogPlayerFaultOnce() {
  if (InterlockedExchange(&gPlayerFaultLogged, 1) == 0) Log("rumble: a fault in the player, motors stopped (logged once)");
}

// Collision events (ticket 13). Both hooks run on the game thread, so these need no lock: OnCollision adds every
// contact on the player's car to gCollisions, and the next sampled tick takes them.
const void*          gPlayerCar = NULL;  // the car the tick sampled last
RumbleCollisionFrame gCollisions;
bool                 gContactSeen = false;

void OnCollision(void* event, const float* impulse, float slideSpeed) {
  RumbleContactReading contact = {};
  if (!RumbleReadContact(event, impulse, slideSpeed, gPlayerCar, contact)) return;
  RumbleAddContact(gCollisions, contact, RumbleGetTime());
  if (!gContactSeen) {
    gContactSeen = true;
    Log(std::string("collision events: first contact on the player's car, ") +
        RumbleHitKindName(RumbleClassifyContact(contact.otherType, contact.otherNormalZ)) + ", mass " +
        std::to_string(contact.mass));
  }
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
  sample.focused = GameHasFocus();
  sample.collisions = gCollisions;  // the contacts since the last sampled tick
  gCollisions       = RumbleCollisionFrame();
  gPlayerCar        = car;

  if (sample.carRead) sample.state = RumbleClassifyDriver(sample.state, sample.car);  // as RumblePlayer plays it

  if (!TickPlayer(sample, TickPad())) LogPlayerFaultOnce();

  if (gTelemetryOn) gTelemetry.Write(sample);
}

// Keeps running when the game stops ticking (offline pause, front end, a hang): stops the motors after the watchdog
// timeout or on focus loss, and with Pad = -1 polls the pads for the last active one.
DWORD WINAPI WatchdogThread(LPVOID) {
  // Windows.Gaming.Input calls can come from here (the trigger path): give the thread an apartment
  CoInitializeEx(NULL, COINIT_MULTITHREADED);
  RumblePadPicker picker;
  double          lastPoll = -1.0;
  while (!gQuit) {
    Sleep(50);
    double now = RumbleGetTime();
    if (gPadSetting == RUMBLE_PAD_LAST_ACTIVE && (lastPoll < 0.0 || now - lastPoll >= 0.25)) {
      lastPoll = now;
      RumblePadReading pads[RUMBLE_MAX_PADS];
      for (int i = 0; i < RUMBLE_MAX_PADS; i++) {
        XINPUT_STATE state = {};
        pads[i].connected  = XInputGetState((DWORD)i, &state) == ERROR_SUCCESS;
        pads[i].packet     = state.dwPacketNumber;
      }
      picker.Update(pads);
      InterlockedExchange(&gActivePad, picker.Pad(RUMBLE_PAD_LAST_ACTIVE));
    }
    if (!WatchdogPlayer(now, GameHasFocus())) LogPlayerFaultOnce();
  }
  return 0;
}

void StartWatchdog(HMODULE module) {
  // the thread runs this module's code until the process exits, so the module must never unload
  HMODULE pinned = NULL;
  GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN, (LPCSTR)module, &pinned);
  HANDLE thread = CreateThread(NULL, 0, &WatchdogThread, NULL, 0, NULL);
  if (thread)
    CloseHandle(thread);
  else
    Log("watchdog: can't start its thread, the motors won't stop on their own if the game stops ticking");
}

void Init(HMODULE module) {
  InitializeCriticalSection(&gLogLock);
  std::string asiPath = ModulePath(module);
  gLogPath            = RumbleLogPathFor(asiPath);
  gSettings           = RumbleLoadSettings(RumbleFileNextTo(asiPath, RUMBLE_INI_NAME), &gPadSetting);

  char strengths[192];
  snprintf(strengths, sizeof(strengths),
           " Intensity=%.2f LeftMotorScale=%.2f RightMotorScale=%.2f SwapMotors=%d Impacts=%.2f Surface=%.2f"
           " Tyres=%.2f Car=%.2f GearShift=%d",
           gSettings.intensity, gSettings.leftMotorScale, gSettings.rightMotorScale, gSettings.swapMotors ? 1 : 0,
           gSettings.category[kRumbleImpacts], gSettings.category[kRumbleSurface], gSettings.category[kRumbleTyres],
           gSettings.category[kRumbleCar], gSettings.gearShift);
  char triggerIntensity[16];
  snprintf(triggerIntensity, sizeof(triggerIntensity), "%.2f", gSettings.triggerIntensity);
  std::string config = std::string("NFSU2_Rumble: Enabled=") + (gSettings.enabled ? "1" : "0") +
                       " Telemetry=" + (gSettings.telemetry ? "1" : "0") + " Pad=" + std::to_string(gPadSetting) +
                       strengths + " ImpulseTriggers=" + std::to_string(gSettings.impulseTriggers) +
                       " TriggerIntensity=" + triggerIntensity +
                       " TriggerPedalScaling=" + (gSettings.triggerPedalScaling ? "1" : "0");
  if (!gSettings.enabled) {
    Log(config + ", nothing installed", true);
    return;
  }

  InitializeCriticalSection(&gLock);
  std::string result;
  gHooked = RumbleInstallTickHook(&OnTick, result);
  Log(config + ", " + result, true);
  if (gHooked) StartWatchdog(module);
  if (gHooked) {
    // without it, impacts keep the speed-drop rule
    RumbleInstallCollisionHook(&OnCollision, result);
    Log(result);
  }

  if (gHooked && gSettings.telemetry) {
    SYSTEMTIME now;
    GetLocalTime(&now);
    char stamp[16];
    snprintf(stamp, sizeof(stamp), "%04u%02u%02u-%02u%02u%02u", now.wYear, now.wMonth, now.wDay, now.wHour,
             now.wMinute, now.wSecond);
    std::string path = RumbleTelemetryPathFor(asiPath, stamp);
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
    // don't leave the motors running after the game exits. No gLock: at process exit the other threads are already
    // gone, possibly holding it. The XInput motors of every pad are zeroed on either output path; Windows.Gaming.Input
    // is not called under the loader lock, so the trigger motors stop when the process releases its gamepads.
    InterlockedExchange(&gQuit, 1);
    RumbleStopAllPads(gBackend, gSettings, true);
    gTelemetry.Flush();
  }
  return TRUE;
}
