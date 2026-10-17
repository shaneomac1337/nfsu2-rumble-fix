/*
// clang-format off
//
//    MIT License
//    Rumble: Copyright (c) 2026 Martin Penkava
//
// clang-format on
*/

// Layouts: troikoss/nfsu2-re @ 1087484 (MIT), src/Speed/Indep/Src/Physics/Collision/Collision.h, checked against
// speed2.exe v1.2 US in Ghidra (docs/research/collision-events.md).

#include "CollisionHook.h"

#include <windows.h>

#include "GameMemory.h"
#include "PrologueHook.h"

namespace {

// CollisionEvent::Accumulate(bVector3* point, bVector3* impulse, float slideSpeed), __thiscall, RET 0xC
typedef void(__thiscall* AccumulateFn)(void* event, const float* point, const float* impulse, float slideSpeed);

AccumulateFn           gOriginal = NULL;
RumbleCollisionHandler gHandler  = NULL;

// CollisionEvent
const uintptr_t kEventWitness = 0x64;  // CollisionBodyWitness*
// CollisionBodyWitness
const uintptr_t kWitnessBodyA = 0x238;
const uintptr_t kWitnessBodyB = 0x23C;
// CollisionBody
const uintptr_t kBodyType    = 0x11;   // signed char type11
const uintptr_t kBodyCar     = 0x130;  // CarCollisionBody::car130 (MoverModeOwner*)
const uintptr_t kBodyFace    = 0x60;   // TrackPolygonCollisionBody::face60, normal z at +0x78
const uintptr_t kFaceNormalZ = 0x78;

// The outer guard: a fault anywhere in the handler must not break the game; RumbleReadContact guards its own reads,
// so reaching this can at worst leak the handler's C++ objects (no /EHa).
void CallHandlerSafely(void* event, const float* impulse, float slideSpeed) {
  __try {
    gHandler(event, impulse, slideSpeed);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
  }
}

// __fastcall with an unused EDX has the shape of the __thiscall original: ECX = this, three stack arguments, callee
// pops 12 bytes. Always runs the original.
void __fastcall AccumulateDetour(void* event, void* /*edx*/, const float* point, const float* impulse, float slideSpeed) {
  if (gHandler) CallHandlerSafely(event, impulse, slideSpeed);
  gOriginal(event, point, impulse, slideSpeed);
}

}  // namespace

bool RumbleInstallCollisionHook(RumbleCollisionHandler handler, std::string& logLine) {
  const std::string fallback = "; impacts use the speed-drop rule";
  gHandler                   = handler;  // the detour can't run before the jump is written
  RumbleHookResult r = RumbleInstallPrologueHook(kRumbleCollisionHook, (const void*)&AccumulateDetour, (void**)&gOriginal);
  logLine            = RumbleDescribeCollisionPrologue(r.code, r.got);
  switch (r.status) {
    case kHookInstalled: logLine = "hooked " + logLine; return true;
    case kHookNoMemory: logLine = "collision events: not hooked, no memory for the trampoline" + fallback; break;
    case kHookNotExecutable:
      logLine = "collision events: not hooked, could not make the trampoline executable" + fallback;
      break;
    case kHookWrongCode: break;
  }
  gHandler = NULL;
  return false;
}

bool RumbleReadContact(const void* event, const float* impulse, float slideSpeed, const void* playerCar,
                       RumbleContactReading& out) {
  if (!event || !impulse || !playerCar) return false;
  __try {
    uintptr_t witness = RumbleAt<uintptr_t>((uintptr_t)event, kEventWitness);
    if (!witness) return false;
    uintptr_t bodies[2] = {RumbleAt<uintptr_t>(witness, kWitnessBodyA), RumbleAt<uintptr_t>(witness, kWitnessBodyB)};
    if (!bodies[0] || !bodies[1]) return false;

    int mine = -1;
    for (int i = 0; i < 2 && mine < 0; i++)
      if (RumbleAt<signed char>(bodies[i], kBodyType) == kRumbleBodyCar && RumbleAt<uintptr_t>(bodies[i], kBodyCar) == (uintptr_t)playerCar)
        mine = i;
    if (mine < 0) return false;
    uintptr_t other = bodies[1 - mine];

    out.otherType    = RumbleAt<signed char>(other, kBodyType);
    out.otherNormalZ = 0.0f;
    if (out.otherType == kRumbleBodyTrack) {
      uintptr_t face = RumbleAt<uintptr_t>(other, kBodyFace);
      if (face) out.otherNormalZ = RumbleAt<float>(face, kFaceNormalZ);
    }
    for (int i = 0; i < 3; i++) out.impulse[i] = impulse[i];
    out.slideSpeed = slideSpeed;
    uintptr_t tuning = RumbleAt<uintptr_t>((uintptr_t)playerCar, kCarTuning);
    out.mass         = tuning ? RumbleAt<float>(tuning, kTuningMass) : 0.0f;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return false;
  }
  return true;
}
