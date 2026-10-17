/*
// clang-format off
//
//    MIT License
//    Rumble: Copyright (c) 2026 Martin Penkava
//
// clang-format on
*/

// The detour on CollisionEvent::Accumulate (0x5a9620, troikoss/nfsu2-re @ 1087484) and the reader that turns one of
// its calls into a RumbleContactReading. The decisions (prologue check, patch and trampoline bytes, what a contact
// means) are pure and tested in RumbleCollisions.h; this is only the part that touches game memory.

#pragma once

#include <string>

#include "RumbleCollisions.h"

// Called on the game thread for every impulse the collision response applies, before the original runs. event: the
// CollisionEvent*; impulse: its 3 floats; slideSpeed: the sliding speed at the contact. The handler reads game memory
// only through RumbleReadContact, which guards itself; the detour adds an outer guard, so any other fault is swallowed
// too, and the original always runs after it.
typedef void (*RumbleCollisionHandler)(void* event, const float* impulse, float slideSpeed);

// Checks the bytes at 0x5a9620 and installs the detour only if they are the stock v1.2 prologue. Returns whether it
// hooked; logLine says what was found either way.
bool RumbleInstallCollisionHook(RumbleCollisionHandler handler, std::string& logLine);

// The contact as seen from playerCar (the MoverModeOwner* the tick samples). False when neither body of the event
// is playerCar's CarCollisionBody, or a pointer on the way is bad.
bool RumbleReadContact(const void* event, const float* impulse, float slideSpeed, const void* playerCar,
                       RumbleContactReading& out);
