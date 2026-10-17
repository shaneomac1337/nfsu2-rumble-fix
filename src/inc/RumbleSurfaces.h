/*
// clang-format off
//
//    MIT License
//    Rumble: Copyright (c) 2026 Martin Penkava
//
// clang-format on
*/

// UG2 surfaces (ticket 07): the one table that maps the game's surface ids to a rumble class, and each class's road
// roll for the core's surface table. Pure, no Windows headers.
//
// The ids are the second int of each 0x98-byte record of the game's surface table at 0x800F78 (name pointer first):
// 1 ROAD ... 28 CAR. The PC FF code (0x406460) agrees: it gives SetSurface levels to 8-11 and 15-17 (dirt, gravel,
// rough road, cobblestone, grass, sidewalk, wood) and none to the road ids, and the GC build's terrain 25 is
// METAL_GRATE as here. That car+0x394/+0x398 hold these ids (and not the 0-based record index), which axle or side
// each one is, and what 0 means are all unconfirmed until the live drive (ticket 04 step list).
// Addresses: troikoss/nfsu2-re @ 1087484 (MIT) for 0x406460 and the car offsets; the table itself is from Ghidra.

#pragma once

#include "RumbleCore.h"

// What a surface feels like. The values index RumbleUG2SurfaceWaves, the table handed to RumbleEffects.
enum RumbleUG2SurfaceClass {
  kSurfaceTarmac,    // roads, and anything not listed: the baseline only
  kSurfaceKerb,      // striped kerbs: a quick run of hits (RumbleDetectKerb)
  kSurfacePavement,  // a knock going up or down the kerb, then smooth
  kSurfaceOffroad,   // dirt, gravel, grass
  kSurfaceRough,     // cobbles, stairs, wood planks, metal grates
  kSurfaceWater,     // puddles and deep water
  kSurfaceClassCount,
};

const int RUMBLE_UG2_SURFACE_NONE = -1;  // id 0: no surface (likely airborne), no surface rumble at all; contact is onGround

// UNCONFIRMED: the whole mapping. Kerbs as ROUGH_ROAD (10) is a guess: the game has no kerb surface, and the FF
// treats 10 as rough. Change the class here and nowhere else.
const signed char RumbleUG2SurfaceClasses[] = {
    RUMBLE_UG2_SURFACE_NONE,  //  0 (no record)
    kSurfaceTarmac,           //  1 ROAD
    kSurfaceTarmac,           //  2 ROAD_WET
    kSurfaceTarmac,           //  3 ROAD_DRIFT
    kSurfaceTarmac,           //  4 ROAD_SMOKE_1
    kSurfaceTarmac,           //  5 ROAD_SMOKE_2
    kSurfaceTarmac,           //  6 ROAD_SMOKE_3
    kSurfaceTarmac,           //  7 ROAD_BRIDGE
    kSurfaceOffroad,          //  8 DIRT         (FF surface level 80)
    kSurfaceOffroad,          //  9 GRAVEL       (80)
    kSurfaceKerb,             // 10 ROUGH_ROAD   (90)
    kSurfaceRough,            // 11 COBBLESTONE  (100)
    kSurfaceRough,            // 12 STAIRS
    kSurfaceWater,            // 13 PUDDLE       (the FF rumbles on it above 23 m/s)
    kSurfaceWater,            // 14 DEEP_WATER
    kSurfaceOffroad,          // 15 GRASS        (40)
    kSurfacePavement,         // 16 SIDEWALK     (100)
    kSurfaceRough,            // 17 WOOD         (140)
    kSurfaceTarmac,           // 18 PLASTIC
    kSurfaceTarmac,           // 19 GLASS
    kSurfaceTarmac,           // 20 SOLID_WALL
    kSurfaceTarmac,           // 21 SEE_THROUGH_WALL
    kSurfaceOffroad,          // 22 PLANT
    kSurfaceTarmac,           // 23 POST
    kSurfaceTarmac,           // 24 PILLAR
    kSurfaceRough,            // 25 METAL_GRATE
    kSurfaceTarmac,           // 26 METAL
    kSurfaceTarmac,           // 27 CHAINLINK
    kSurfaceTarmac,           // 28 CAR
};

// the class of a raw surface id; unknown ids are tarmac, 0 is RUMBLE_UG2_SURFACE_NONE
inline int RumbleUG2SurfaceClassOf(int id) {
  if (id < 0 || id >= (int)(sizeof(RumbleUG2SurfaceClasses) / sizeof(RumbleUG2SurfaceClasses[0]))) return kSurfaceTarmac;
  return RumbleUG2SurfaceClasses[id];
}

// Road roll per class, PS2 FFBWaveRecord shape {freq min, amp min, offset min, x min, freq max, amp max, offset max,
// x max}, x = speed in m/s; channels 0 left low, 1 left high, 2 right low, 3 right high. The core plays the strongest
// wheel's record per channel at RUMBLE_SURFACE_WAVE_SCALE (0.4).
//
// Every class starts at the baseline at a standstill, so the baseline is always there while a wheel is down: tarmac
// is a steady offset of 0.03 heavy / 0.05 light, rising to 0.08 / 0.17 by 50 km/h (the GC road-noise speed ramp),
// i.e. at most 3 % / 7 % on the motors, under the weakest event (a 0-strength bump knocks at 28 % / 17.5 %).
// Off-road, rough and water rise from there with speed to a full, wavy texture.
const RumbleWaveRecord RUMBLE_BASELINE_HEAVY = {0.0f, 0.0f, 0.03f, 0.0f, 0.0f, 0.0f, 0.08f, 13.9f};
const RumbleWaveRecord RUMBLE_BASELINE_LIGHT = {0.0f, 0.0f, 0.05f, 0.0f, 25.0f, 0.02f, 0.15f, 13.9f};
const RumbleWaveRecord RUMBLE_NO_WAVE        = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};

const RumbleSurfaceWaves RumbleUG2SurfaceWaves[kSurfaceClassCount] = {
    // tarmac
    {{RUMBLE_BASELINE_HEAVY, RUMBLE_NO_WAVE, RUMBLE_BASELINE_LIGHT, RUMBLE_NO_WAVE}, 4, {}, 0},
    // kerb: the hits are events, the roll is the baseline
    {{RUMBLE_BASELINE_HEAVY, RUMBLE_NO_WAVE, RUMBLE_BASELINE_LIGHT, RUMBLE_NO_WAVE}, 4, {}, 0},
    // pavement
    {{RUMBLE_BASELINE_HEAVY, RUMBLE_NO_WAVE, RUMBLE_BASELINE_LIGHT, RUMBLE_NO_WAVE}, 4, {}, 0},
    // off-road: a slow heavy roll and a light grain, both growing with speed
    {{{8.0f, 0.03f, 0.03f, 0.0f, 14.0f, 0.30f, 0.35f, 30.0f},
      RUMBLE_NO_WAVE,
      {18.0f, 0.03f, 0.05f, 0.0f, 32.0f, 0.25f, 0.40f, 30.0f},
      RUMBLE_NO_WAVE},
     4, {}, 0},
    // rough: a quicker rattle, lighter on the heavy motor
    {{{12.0f, 0.03f, 0.03f, 0.0f, 22.0f, 0.20f, 0.25f, 30.0f},
      RUMBLE_NO_WAVE,
      {25.0f, 0.05f, 0.05f, 0.0f, 45.0f, 0.25f, 0.35f, 30.0f},
      RUMBLE_NO_WAVE},
     4, {}, 0},
    // water: a slow heavy drag
    {{{3.0f, 0.02f, 0.03f, 0.0f, 5.0f, 0.15f, 0.35f, 30.0f}, RUMBLE_NO_WAVE, RUMBLE_BASELINE_LIGHT, RUMBLE_NO_WAVE}, 4, {}, 0},
};
