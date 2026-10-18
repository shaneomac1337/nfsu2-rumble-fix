/*
// clang-format off
//
//    MIT License
//    Rumble: Copyright (c) 2026 Martin Penkava
//
// clang-format on
*/

// What the readers share about game memory: the one read primitive and the car offsets more than one reader needs.
// Every RumbleAt call must sit inside a __try of its own reader.
//
// Offsets: troikoss/nfsu2-re @ 1087484 (MIT), https://github.com/troikoss/nfsu2-re (VehicleMover.h), checked against
// speed2.exe v1.2 US in Ghidra (docs/research/car-snapshot.md, docs/research/collision-events.md).

#pragma once

#include <stdint.h>

// the T at base + offset, read once (volatile: the game thread writes it)
template <class T>
inline T RumbleAt(uintptr_t base, uintptr_t offset) {
  return *(const volatile T*)(base + offset);
}

// car (MoverModeOwner)
const uintptr_t kCarTuning = 0x20;  // physics/tuning info pointer
// physics/tuning info, *(car+0x20)
const uintptr_t kTuningMass   = 0x110;  // body mass: the impact rumble divides by it (0x5a9620), MoverBody 0x59B940 copies it
const uintptr_t kTuningMaxRpm = 0x1F8;  // the HUD rev gauge's full scale (0x4C68D0)
