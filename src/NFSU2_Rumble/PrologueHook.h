/*
// clang-format off
//
//    MIT License
//    Rumble: Copyright (c) 2026 Martin Penkava
//
// clang-format on
*/

// Installs one RumblePrologueHook (RumbleHook.h): the part that reads and writes game code. The tick hook and the
// collision hook both go through it and only add their detour and log lines.

#pragma once

#include "RumbleHook.h"

enum RumbleHookStatus {
  kHookInstalled,
  kHookWrongCode,       // the site isn't the stock prologue (RumbleCheckPrologue says why); nothing written
  kHookNoMemory,        // no memory for the trampoline; nothing written
  kHookNotExecutable,   // the trampoline couldn't be made executable; nothing written
};

struct RumbleHookResult {
  RumbleHookStatus status;
  unsigned char    code[RUMBLE_HOOK_MAX_BYTES];  // what was at the site, for the log line
  size_t           got;                          // how many of those bytes were readable
};

// Reads the site and, only when it holds the stock prologue, builds the trampoline, stores it in *original and then
// writes the jump to detour. *original is set before the jump exists, so the detour can always call it.
RumbleHookResult RumbleInstallPrologueHook(const RumblePrologueHook& hook, const void* detour, void** original);
