/*
// clang-format off
//
//    MIT License
//    Rumble: Copyright (c) 2026 Martin Penkava
//
// clang-format on
*/

// The pure half of the collision-event path (ticket 13). The game's collision response calls
// CollisionEvent::Accumulate (0x5a9620) once per impulse it applies; the ASI hooks it and adds every call that
// touches the player's car to a RumbleCollisionFrame, which the next tick hands to the detectors. No Windows headers
// and no game memory, so the host tests drive it.
//
// Names and layouts: troikoss/nfsu2-re @ 1087484 (MIT), src/Speed/Indep/Src/Physics/Collision/Collision.h.
// What the arguments mean and how the game turns them into its own (unused) impact rumble:
// docs/research/collision-events.md.

#pragma once

#include <math.h>

#include "RumbleHook.h"

// CollisionBody::type11
enum RumbleBodyType {
  kRumbleBodyCar    = 0,  // CarCollisionBody, the car at +0x130
  kRumbleBodyObject = 1,  // a world object (signs, cones, bins); the game's rumble scales its hits x10
  kRumbleBodyTrack  = 3,  // TrackPolygonCollisionBody: walls, barriers, the ground
};

// what the player's car touched
enum RumbleHitKind {
  kRumbleHitNone,
  kRumbleHitWall,    // a track polygon that isn't floor-like (walls, barriers, slopes)
  kRumbleHitCar,     // another car
  kRumbleHitObject,  // a world object
  kRumbleHitGround,  // a floor-like track polygon (|normal z| > 0.7): the chassis on the road, a landing
  kRumbleHitOther,   // a body type not seen in the game's checks
};

// a polygon steeper than this is floor-like (CollisionEvent::IsTouching 0x5a01b0, collisionFloorNormalLimit)
const float RUMBLE_FLOOR_NORMAL_Z = 0.7f;

// One Accumulate call on the player's car, as the reader takes it from game memory.
struct RumbleContactReading {
  int   otherType;     // the other body's type11
  float otherNormalZ;  // a track polygon's face normal z (*(body+0x60)+0x78); 0 for other bodies
  float impulse[3];    // the impulse applied at the contact
  float slideSpeed;    // the sliding (tangential) speed at the contact, m/s
  float mass;          // the player's car mass, *(*(car+0x20)+0x110)
};

// Every contact on the player's car since the last tick.
struct RumbleCollisionFrame {
  int           contacts;    // Accumulate calls, any kind
  double        time;        // when the last one came, s, RumbleGetTime()
  float         hitInput;    // the strongest impact input, in the game's own units (see RumbleImpactInput)
  RumbleHitKind hitKind;     // what that strongest contact was against
  float         slideSpeed;  // the fastest sliding contact against a wall, a car or an object, m/s
};

inline const char* RumbleHitKindName(RumbleHitKind kind) {
  switch (kind) {
    case kRumbleHitNone: return "-";
    case kRumbleHitWall: return "wall";
    case kRumbleHitCar: return "car";
    case kRumbleHitObject: return "object";
    case kRumbleHitGround: return "ground";
    case kRumbleHitOther: return "other";
  }
  return "?";
}

inline RumbleHitKind RumbleClassifyContact(int otherType, float otherNormalZ) {
  switch (otherType) {
    case kRumbleBodyCar: return kRumbleHitCar;
    case kRumbleBodyObject: return kRumbleHitObject;
    case kRumbleBodyTrack: return fabsf(otherNormalZ) > RUMBLE_FLOOR_NORMAL_Z ? kRumbleHitGround : kRumbleHitWall;
  }
  return kRumbleHitOther;
}

// The game's own impact rumble input (0x5a9620, end): |impulse| * min(1, 1.3 / mass), x10 against a world object.
// Its rumble type 0 (Impact) takes inputs 2 .. 11, the same as the GameCube build.
inline float RumbleImpactInput(const RumbleContactReading& c) {
  float size   = sqrtf(c.impulse[0] * c.impulse[0] + c.impulse[1] * c.impulse[1] + c.impulse[2] * c.impulse[2]);
  float factor = c.mass > 1.3f ? 1.3f / c.mass : 1.0f;
  float input  = size * factor;
  if (c.otherType == kRumbleBodyObject) input *= 10.0f;
  return input;
}

inline void RumbleAddContact(RumbleCollisionFrame& f, const RumbleContactReading& c, double time) {
  RumbleHitKind kind  = RumbleClassifyContact(c.otherType, c.otherNormalZ);
  float         input = RumbleImpactInput(c);
  f.contacts++;
  f.time = time;
  if (input > f.hitInput) {
    f.hitInput = input;
    f.hitKind  = kind;
  }
  bool scrapes = kind == kRumbleHitWall || kind == kRumbleHitCar || kind == kRumbleHitObject;
  if (scrapes && c.slideSpeed > f.slideSpeed) f.slideSpeed = c.slideSpeed;
}

// --- the hook ---
//
// CollisionEvent::Accumulate(bVector3* point, bVector3* impulse, float slideSpeed), __thiscall, RET 0xC. Called only
// from the contact resolver 0x5af0e0 (0x5af77a); nothing else jumps into its first 16 bytes and no pointer to it is
// stored. Its prologue has the same shape as the tick's, so the patch works the same way: the first three
// instructions (push ebp / mov ebp,esp / and esp,-16; 6 bytes, none IP-relative) move to the trampoline, which
// resumes at 0x5a9626 (sub esp,0x34). The function addresses its arguments through ebp and leaves through
// mov esp,ebp / pop ebp / ret 0xC.

const uint32_t      RUMBLE_COLLISION_ADDR                = 0x5a9620;
const unsigned char kRumbleCollisionPrologue[]           = {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF0, 0x83, 0xEC, 0x34};
const size_t        RUMBLE_COLLISION_CHECK_BYTES         = sizeof(kRumbleCollisionPrologue);
const size_t        RUMBLE_COLLISION_STOLEN_BYTES        = 6;
const uint32_t      RUMBLE_COLLISION_RESUME_ADDR         = RUMBLE_COLLISION_ADDR + RUMBLE_COLLISION_STOLEN_BYTES;
const size_t        RUMBLE_COLLISION_TRAMPOLINE_BYTES    = RUMBLE_COLLISION_STOLEN_BYTES + 5;

inline RumblePrologueCheck RumbleCheckCollisionPrologue(const unsigned char* bytes, size_t count) {
  if (!bytes || count < RUMBLE_COLLISION_CHECK_BYTES) return kPrologueUnreadable;
  bool match = true;
  for (size_t i = 0; i < RUMBLE_COLLISION_CHECK_BYTES; i++) match = match && bytes[i] == kRumbleCollisionPrologue[i];
  if (match) return kPrologueMatch;
  if (bytes[0] == 0xE9 || bytes[0] == 0xEB) return kPrologueHooked;
  if (bytes[0] == 0xFF && bytes[1] == 0x25) return kPrologueHooked;
  if (bytes[0] == 0x68 && bytes[5] == 0xC3) return kPrologueHooked;
  return kPrologueUnknown;
}

// the one log line the collision hook writes; when it doesn't hook, impacts keep the speed-drop rule
inline std::string RumbleDescribeCollisionPrologue(const unsigned char* bytes, size_t count) {
  const std::string   head     = "collision events: ";
  const std::string   fallback = "; impacts use the speed-drop rule";
  RumblePrologueCheck check    = RumbleCheckCollisionPrologue(bytes, count);
  if (check == kPrologueMatch) return head + "0x5a9620 matches speed2.exe v1.2 US";
  if (check == kPrologueUnreadable) return head + "not hooked, 0x5a9620 is not readable" + fallback;

  std::string found = " (found " + RumbleHexBytes(bytes, RUMBLE_COLLISION_CHECK_BYTES) + ", expected " +
                      RumbleHexBytes(kRumbleCollisionPrologue, RUMBLE_COLLISION_CHECK_BYTES) + ")";
  if (check == kPrologueHooked) return head + "not hooked, 0x5a9620 is already patched by another mod" + found + fallback;
  return head + "not hooked, unknown code at 0x5a9620" + found + fallback;
}

inline void RumbleBuildCollisionPatch(uint32_t detourAddr, unsigned char out[RUMBLE_COLLISION_STOLEN_BYTES]) {
  RumbleWriteJmp(out, RUMBLE_COLLISION_ADDR, detourAddr);
  for (size_t i = 5; i < RUMBLE_COLLISION_STOLEN_BYTES; i++) out[i] = 0x90;
}

inline void RumbleBuildCollisionTrampoline(uint32_t trampolineAddr, unsigned char out[RUMBLE_COLLISION_TRAMPOLINE_BYTES]) {
  for (size_t i = 0; i < RUMBLE_COLLISION_STOLEN_BYTES; i++) out[i] = kRumbleCollisionPrologue[i];
  RumbleWriteJmp(out + RUMBLE_COLLISION_STOLEN_BYTES, trampolineAddr + RUMBLE_COLLISION_STOLEN_BYTES,
                 RUMBLE_COLLISION_RESUME_ADDR);
}
