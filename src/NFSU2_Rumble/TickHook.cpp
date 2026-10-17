/*
// clang-format off
//
//    MIT License
//    Rumble: Copyright (c) 2026 Martin Penkava
//
// clang-format on
*/

#include <injector/injector.hpp>

#include <string.h>

#include "RumbleHook.h"
#include "TickHook.h"

namespace {

// HumanSteering::UpdateForceFeedback(float input, int device), __thiscall, RET 8 (troikoss/nfsu2-re @ 1087484,
// HumanSteeringFeedback.cpp). Points at the trampoline once hooked.
typedef void(__thiscall* TickFn)(void* steering, float input, int device);

TickFn            gOriginal = NULL;
RumbleTickHandler gHandler  = NULL;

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

// copies up to count bytes from addr; returns how many were readable
size_t ReadCode(uint32_t addr, unsigned char* out, size_t count) {
  MEMORY_BASIC_INFORMATION info;
  if (!VirtualQuery((const void*)addr, &info, sizeof(info)) || info.State != MEM_COMMIT) return 0;
  if (info.Protect & (PAGE_NOACCESS | PAGE_GUARD)) return 0;
  size_t inRegion = (size_t)((uintptr_t)info.BaseAddress + info.RegionSize - addr);
  if (count > inRegion) count = inRegion;
  __try {
    memcpy(out, (const void*)addr, count);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return 0;
  }
  return count;
}

}  // namespace

bool RumbleInstallTickHook(RumbleTickHandler handler, std::string& logLine) {
  unsigned char code[RUMBLE_TICK_CHECK_BYTES];
  size_t        got = ReadCode(RUMBLE_TICK_ADDR, code, sizeof(code));
  logLine           = RumbleDescribeTickPrologue(code, got);
  if (RumbleCheckTickPrologue(code, got) != kPrologueMatch) return false;

  unsigned char* tramp =
      (unsigned char*)VirtualAlloc(NULL, RUMBLE_TICK_TRAMPOLINE_BYTES, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
  if (!tramp) {
    logLine = "not hooked: no memory for the trampoline";
    return false;
  }
  RumbleBuildTickTrampoline((uint32_t)(uintptr_t)tramp, tramp);
  DWORD oldProtect;
  if (!VirtualProtect(tramp, RUMBLE_TICK_TRAMPOLINE_BYTES, PAGE_EXECUTE_READ, &oldProtect)) {
    VirtualFree(tramp, 0, MEM_RELEASE);
    logLine = "not hooked: could not make the trampoline executable";
    return false;
  }
  FlushInstructionCache(GetCurrentProcess(), tramp, RUMBLE_TICK_TRAMPOLINE_BYTES);

  gHandler  = handler;
  gOriginal = (TickFn)(void*)tramp;

  unsigned char patch[RUMBLE_TICK_STOLEN_BYTES];
  RumbleBuildTickPatch((uint32_t)(uintptr_t)&TickDetour, patch);
  injector::WriteMemoryRaw(RUMBLE_TICK_ADDR, patch, sizeof(patch), true);
  FlushInstructionCache(GetCurrentProcess(), (void*)RUMBLE_TICK_ADDR, sizeof(patch));

  logLine = "hooked: " + logLine;
  return true;
}
