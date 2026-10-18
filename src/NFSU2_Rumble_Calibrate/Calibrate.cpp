/*
// clang-format off
//
//    MIT License
//    Rumble: Copyright (c) 2026 Martin Penkava
//
// clang-format on
*/

// Motor calibration: steps each motor of one XInput pad through low levels, so the player can feel where it starts
// to spin. The lowest level that is clearly felt is that motor's floor (the motor floor constants in RumbleCore.h).
// Standalone: plain XInput, no game, no Windows.Gaming.Input, no ini.
//
// Usage: NFSU2_Rumble_Calibrate.exe [pad]   pad = 0 - 3, default the first connected pad

#include <windows.h>
#include <Xinput.h>

#include <cstdio>
#include <cstdlib>

namespace {

const int kMaxPercent = 40;
const int kStepPercent = 2;
const DWORD kHoldMs = 1500;
const DWORD kSilenceMs = 1000;

volatile LONG gPad = -1;

void SetMotors(DWORD pad, WORD heavy, WORD light) {
  XINPUT_VIBRATION vib = {heavy, light};
  XInputSetState(pad, &vib);
}

void StopMotors() {
  LONG pad = gPad;
  if (pad >= 0) SetMotors((DWORD)pad, 0, 0);
}

// Ctrl+C, Ctrl+Break and closing the console window all land here, on another thread
BOOL WINAPI OnConsoleCtrl(DWORD) {
  StopMotors();
  ExitProcess(1);
}

bool Connected(DWORD pad) {
  XINPUT_STATE state;
  return XInputGetState(pad, &state) == ERROR_SUCCESS;
}

WORD PercentToLevel(int percent) { return (WORD)(percent * 65535 / 100); }

enum Motor { kHeavy, kLight };

void StepMotor(DWORD pad, Motor motor) {
  const char* name = motor == kHeavy ? "heavy (left)" : "light (right)";
  std::printf("\n%s motor, %d - %d %% in %d %% steps (%.1f s each, %.1f s silence between)\n", name, kStepPercent,
              kMaxPercent, kStepPercent, kHoldMs / 1000.0, kSilenceMs / 1000.0);
  for (int percent = kStepPercent; percent <= kMaxPercent; percent += kStepPercent) {
    WORD level = PercentToLevel(percent);
    std::printf("  %s %3d %%  (%5u / 65535) ... ", name, percent, (unsigned)level);
    std::fflush(stdout);
    SetMotors(pad, motor == kHeavy ? level : 0, motor == kLight ? level : 0);
    Sleep(kHoldMs);
    SetMotors(pad, 0, 0);
    std::printf("off\n");
    Sleep(kSilenceMs);
  }
}

}  // namespace

int main(int argc, char** argv) {
  int pad = -1;
  if (argc > 1) {
    char* end = NULL;
    long slot = std::strtol(argv[1], &end, 10);
    if (end == argv[1] || *end != '\0' || slot < 0 || slot > 3) {
      std::printf("usage: %s [pad]   pad = 0 - 3, default the first connected pad\n", argv[0]);
      return 2;
    }
    if (!Connected((DWORD)slot)) {
      std::printf("no XInput pad connected in slot %ld\n", slot);
      return 1;
    }
    pad = (int)slot;
  } else {
    for (int slot = 0; slot < XUSER_MAX_COUNT && pad < 0; ++slot)
      if (Connected((DWORD)slot)) pad = slot;
    if (pad < 0) {
      std::printf("no XInput pad connected\n");
      return 1;
    }
  }

  gPad = pad;
  SetConsoleCtrlHandler(OnConsoleCtrl, TRUE);
  std::atexit(StopMotors);
  SetMotors((DWORD)pad, 0, 0);

  std::printf("Rumble calibration on XInput pad %d. Hold the pad as you would while playing.\n", pad);
  std::printf("Note the lowest level of each motor that you clearly feel spinning. Ctrl+C stops at any time.\n");

  StepMotor((DWORD)pad, kHeavy);
  StepMotor((DWORD)pad, kLight);

  StopMotors();
  std::printf("\nDone. The lowest clearly felt level of each motor is its motor floor.\n");
  return 0;
}
