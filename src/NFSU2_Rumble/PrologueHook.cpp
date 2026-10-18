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

#include "PrologueHook.h"

namespace {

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

RumbleHookResult RumbleInstallPrologueHook(const RumblePrologueHook& hook, const void* detour, void** original) {
  RumbleHookResult result = {};
  result.got              = ReadCode(hook.addr, result.code, hook.checkBytes);
  if (RumbleCheckPrologue(hook, result.code, result.got) != kPrologueMatch) {
    result.status = kHookWrongCode;
    return result;
  }

  size_t         size  = RumbleTrampolineBytes(hook);
  unsigned char* tramp = (unsigned char*)VirtualAlloc(NULL, size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
  if (!tramp) {
    result.status = kHookNoMemory;
    return result;
  }
  RumbleBuildTrampoline(hook, (uint32_t)(uintptr_t)tramp, tramp);
  DWORD oldProtect;
  if (!VirtualProtect(tramp, size, PAGE_EXECUTE_READ, &oldProtect)) {
    VirtualFree(tramp, 0, MEM_RELEASE);
    result.status = kHookNotExecutable;
    return result;
  }
  FlushInstructionCache(GetCurrentProcess(), tramp, size);
  *original = tramp;

  unsigned char patch[RUMBLE_HOOK_MAX_BYTES];
  RumbleBuildPatch(hook, (uint32_t)(uintptr_t)detour, patch);
  injector::WriteMemoryRaw(hook.addr, patch, hook.stolenBytes, true);
  FlushInstructionCache(GetCurrentProcess(), (void*)hook.addr, hook.stolenBytes);

  result.status = kHookInstalled;
  return result;
}
