/*
// clang-format off
//
//    MIT License
//    Rumble: Copyright (c) 2026 Martin Penkava
//
// clang-format on
*/

// Reads the game-state globals and the player's car out of game memory. Each read is fault-protected: a bad pointer
// makes it return false and the tick skips the snapshot. Only the memory access lives here; what the values mean is
// RumbleGame.h (pure, tested).
//
// Addresses and offsets: troikoss/nfsu2-re @ 1087484 (MIT), https://github.com/troikoss/nfsu2-re
// Status of every field: docs/research/car-snapshot.md.

#pragma once

#include "RumbleGame.h"

// The game-state globals and the main-loop frame counter *0x7FB724.
bool RumbleReadGlobals(RumbleUG2Globals& globals, unsigned& frame);

// The car behind the tick's HumanSteering* (car = *(void**)steering), or NULL when it isn't a human car with a race
// entry (the same first two checks 0x406460 makes) or the pointer is bad.
const void* RumbleReadPlayerCar(const void* steering);

// Every car field of the snapshot. False when any pointer on the way is null or bad.
bool RumbleReadCar(const void* car, RumbleUG2Car& out);
