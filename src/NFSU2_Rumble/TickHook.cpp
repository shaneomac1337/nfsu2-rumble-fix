/*
// clang-format off
//
//    MIT License
//    Rumble: Copyright (c) 2026 Martin Penkava
//
// clang-format on
*/

#include "TickHook.h"

#include <windows.h>

#include "PrologueHook.h"

namespace {

// HumanSteering::UpdateForceFeedback(float input, int device), __thiscall, RET 8 (troikoss/nfsu2-re @ 1087484,
// HumanSteeringFeedback.cpp). Points at the trampoline once hooked.
typedef void(__thiscall* TickFn)(void* steering, float input, int device);

TickFn            gOriginal = NULL;
RumbleTickHandler gHandler  = NULL;

// The outer guard: a fault anywhere in the handler must not break the game. The handler keeps its own guards around
// its memory reads and its locked work (dllmain.cpp), so gLock is released and the pads stopped before this one sees a
// fault; reaching it can at worst leak the handler's C++ objects (no /EHa).
void CallHandlerSafely(void* steering, float input, int device) {
  __try {
    gHandler(steering, input, device);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
  }
}

// __fastcall with an unused EDX has the same shape as the __thiscall original: ECX = this, two stack arguments,
// callee pops 8 bytes. Always runs the original, so the game's own checks and a real FF wheel behave as before.
void __fastcall TickDetour(void* steering, void* /*edx*/, float input, int device) {
  if (gHandler) CallHandlerSafely(steering, input, device);
  gOriginal(steering, input, device);
}

}  // namespace

bool RumbleInstallTickHook(RumbleTickHandler handler, std::string& logLine) {
  gHandler           = handler;  // the detour can't run before the jump is written
  RumbleHookResult r = RumbleInstallPrologueHook(kRumbleTickHook, (const void*)&TickDetour, (void**)&gOriginal);
  logLine            = RumbleDescribeTickPrologue(r.code, r.got);
  switch (r.status) {
    case kHookInstalled: logLine = "hooked: " + logLine; return true;
    case kHookNoMemory: logLine = "not hooked: no memory for the trampoline"; break;
    case kHookNotExecutable: logLine = "not hooked: could not make the trampoline executable"; break;
    case kHookWrongCode: break;
  }
  gHandler = NULL;
  return false;
}
