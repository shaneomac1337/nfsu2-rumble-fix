/*
// clang-format off
//
//    MIT License
//    Rumble: Copyright (c) 2026 Martin Penkava
//
// clang-format on
*/

// The detour on the per-frame tick HumanSteering::UpdateForceFeedback (0x406460, troikoss/nfsu2-re @ 1087484).
// The decisions (prologue check, patch and trampoline bytes) are pure and tested in RumbleHook.h; this is only the
// part that touches game memory.

#pragma once

#include <string>

// Called once per frame per human car (twice for driver type 2, docs/research/pc-tick-hook.md section 3.3), on the
// game thread, before the original runs. steering: the HumanSteering* (car = *(void**)steering); input: the steering
// value; device: the input-device slot. The handler guards its own game-memory reads (CarReader.cpp) and its locked
// work; the detour adds an outer guard, so any other fault is swallowed too, and the original always runs after it.
typedef void (*RumbleTickHandler)(void* steering, float input, int device);

// Checks the bytes at 0x406460 and installs the detour only if they are the stock v1.2 prologue. Returns whether it
// hooked; logLine says what was found either way.
bool RumbleInstallTickHook(RumbleTickHandler handler, std::string& logLine);
