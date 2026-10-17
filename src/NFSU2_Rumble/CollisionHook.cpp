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

#include <injector/injector.hpp>

#include <string.h>

#include "CollisionHook.h"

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
const uintptr_t kBodyType = 0x11;   // signed char type11
const uintptr_t kBodyCar  = 0x130;  // CarCollisionBody::car130 (MoverModeOwner*)
const uintptr_t kBodyFace = 0x60;   // TrackPolygonCollisionBody::face60, normal z at +0x78
const uintptr_t kFaceNormalZ = 0x78;
// MoverModeOwner: the mass the game's impact rumble divides by, *(car+0x20)+0x110
const uintptr_t kCarTuning = 0x20;
const uintptr_t kTuningMass = 0x110;

template <class T>
T At(uintptr_t base, uintptr_t offset) {
  return *(const volatile T*)(base + offset);
}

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

bool RumbleInstallCollisionHook(RumbleCollisionHandler handler, std::string& logLine) {
  unsigned char code[RUMBLE_COLLISION_CHECK_BYTES];
  size_t        got = ReadCode(RUMBLE_COLLISION_ADDR, code, sizeof(code));
  logLine           = RumbleDescribeCollisionPrologue(code, got);
  if (RumbleCheckCollisionPrologue(code, got) != kPrologueMatch) return false;

  unsigned char* tramp =
      (unsigned char*)VirtualAlloc(NULL, RUMBLE_COLLISION_TRAMPOLINE_BYTES, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
  if (!tramp) {
    logLine = "collision events: not hooked, no memory for the trampoline; impacts use the speed-drop rule";
    return false;
  }
  RumbleBuildCollisionTrampoline((uint32_t)(uintptr_t)tramp, tramp);
  DWORD oldProtect;
  if (!VirtualProtect(tramp, RUMBLE_COLLISION_TRAMPOLINE_BYTES, PAGE_EXECUTE_READ, &oldProtect)) {
    VirtualFree(tramp, 0, MEM_RELEASE);
    logLine = "collision events: not hooked, could not make the trampoline executable; impacts use the speed-drop rule";
    return false;
  }
  FlushInstructionCache(GetCurrentProcess(), tramp, RUMBLE_COLLISION_TRAMPOLINE_BYTES);

  gHandler  = handler;
  gOriginal = (AccumulateFn)(void*)tramp;

  unsigned char patch[RUMBLE_COLLISION_STOLEN_BYTES];
  RumbleBuildCollisionPatch((uint32_t)(uintptr_t)&AccumulateDetour, patch);
  injector::WriteMemoryRaw(RUMBLE_COLLISION_ADDR, patch, sizeof(patch), true);
  FlushInstructionCache(GetCurrentProcess(), (void*)RUMBLE_COLLISION_ADDR, sizeof(patch));

  logLine = "hooked " + logLine;
  return true;
}

bool RumbleReadContact(const void* event, const float* impulse, float slideSpeed, const void* playerCar,
                       RumbleContactReading& out) {
  if (!event || !impulse || !playerCar) return false;
  __try {
    uintptr_t witness = At<uintptr_t>((uintptr_t)event, kEventWitness);
    if (!witness) return false;
    uintptr_t bodies[2] = {At<uintptr_t>(witness, kWitnessBodyA), At<uintptr_t>(witness, kWitnessBodyB)};
    if (!bodies[0] || !bodies[1]) return false;

    int mine = -1;
    for (int i = 0; i < 2 && mine < 0; i++)
      if (At<signed char>(bodies[i], kBodyType) == kRumbleBodyCar && At<uintptr_t>(bodies[i], kBodyCar) == (uintptr_t)playerCar)
        mine = i;
    if (mine < 0) return false;
    uintptr_t other = bodies[1 - mine];

    out.otherType    = At<signed char>(other, kBodyType);
    out.otherNormalZ = 0.0f;
    if (out.otherType == kRumbleBodyTrack) {
      uintptr_t face = At<uintptr_t>(other, kBodyFace);
      if (face) out.otherNormalZ = At<float>(face, kFaceNormalZ);
    }
    for (int i = 0; i < 3; i++) out.impulse[i] = impulse[i];
    out.slideSpeed = slideSpeed;
    uintptr_t tuning = At<uintptr_t>((uintptr_t)playerCar, kCarTuning);
    out.mass         = tuning ? At<float>(tuning, kTuningMass) : 0.0f;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return false;
  }
  return true;
}
