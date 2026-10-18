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
  kSurfaceTarmac,    // roads, and anything not listed: no road texture
  kSurfaceKerb,      // striped kerbs: a quick run of hits (RumbleDetectKerb)
  kSurfaceOffroad,   // dirt, gravel, grass
  kSurfaceRough,     // cobbles, stairs, wood planks, metal grates
  kSurfaceWater,     // puddles and deep water
  kSurfaceWetRoad,   // wet tarmac: no road texture, a softer tyre feel
  kSurfaceConcrete,  // sidewalk and bridge decks: no road texture, a grainier tyre feel
  kSurfaceMetal,     // metal plates: no road texture, a buzzy tyre feel
  kSurfaceClassCount,
};

const int RUMBLE_UG2_SURFACE_NONE = -1;  // id 0: no surface (likely airborne), no surface rumble at all; contact is onGround

// UNCONFIRMED: the whole mapping. Kerbs as ROUGH_ROAD (10) is a guess: the game has no kerb surface, and the FF
// treats 10 as rough. Change the class here and nowhere else.
const signed char RumbleUG2SurfaceClasses[] = {
    RUMBLE_UG2_SURFACE_NONE,  //  0 (no record)
    kSurfaceTarmac,           //  1 ROAD
    kSurfaceWetRoad,          //  2 ROAD_WET
    kSurfaceTarmac,           //  3 ROAD_DRIFT
    kSurfaceTarmac,           //  4 ROAD_SMOKE_1
    kSurfaceTarmac,           //  5 ROAD_SMOKE_2
    kSurfaceTarmac,           //  6 ROAD_SMOKE_3
    kSurfaceConcrete,         //  7 ROAD_BRIDGE
    kSurfaceOffroad,          //  8 DIRT         (FF surface level 80)
    kSurfaceOffroad,          //  9 GRAVEL       (80)
    kSurfaceKerb,             // 10 ROUGH_ROAD   (90)
    kSurfaceRough,            // 11 COBBLESTONE  (100)
    kSurfaceRough,            // 12 STAIRS
    kSurfaceWater,            // 13 PUDDLE       (the FF rumbles on it above 23 m/s)
    kSurfaceWater,            // 14 DEEP_WATER
    kSurfaceOffroad,          // 15 GRASS        (40)
    kSurfaceConcrete,         // 16 SIDEWALK     (100) came and went mid-road in the first live drive: not the kerb
    kSurfaceRough,            // 17 WOOD         (140)
    kSurfaceTarmac,           // 18 PLASTIC
    kSurfaceTarmac,           // 19 GLASS
    kSurfaceTarmac,           // 20 SOLID_WALL
    kSurfaceTarmac,           // 21 SEE_THROUGH_WALL
    kSurfaceOffroad,          // 22 PLANT
    kSurfaceTarmac,           // 23 POST
    kSurfaceTarmac,           // 24 PILLAR
    kSurfaceRough,            // 25 METAL_GRATE
    kSurfaceMetal,            // 26 METAL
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
// Motor roles (ADR 0003): the heavy motor plays no road texture, only the steady speed-scaled roll of off-road and
// water (a constant offset, no wave); every wave and grain is on the light channels (2, 3).
//
// Tarmac, its wet, concrete and metal variants, and kerbs play no road texture: on smooth road a straight is silent, and
// the tyres in a corner are the only steady feel (the grip waves below). The user found the old light-motor Baseline
// and the engine shimmer there too strong and noticeable and asked for them gone (2026-10-18). Water keeps that light hiss under its slow wave: an offset of 0.20
// rising to 0.25 by 50 km/h with a faint 25 Hz shimmer, 8-10 % on the motor. The heavy rolls start at 0.3 (12 %, just over
// the heavy floor of 10 %) so they are felt as soon as the car rolls. The core fades every roll out towards a standstill
// (RUMBLE_ROAD_FULL_SPEED) and the motor floor cuts it to 0 on the way, so a stopped car plays none of it.
//
// Grip waves, x = the tyre feel 0-1 (RumbleCore.h, RUMBLE_GRIP_*), played as they are on the light channels: each
// starts at an offset under the light floor (8 %), so a gentle bend eases in, and tops out near 18 %: the light motor's
// shimmer, never a rumble, and under every event (kerb ticks included). The grain is what tells the surfaces apart, so a change of tarmac is felt in the next corner: plain road
// smooth, wet road softer and weaker, concrete and kerbs grainier, metal a buzz, off-road and cobbles rough, water slippery.
const RumbleWaveRecord RUMBLE_WATER_HISS = {0.0f, 0.0f, 0.20f, 0.0f, 25.0f, 0.02f, 0.25f, 13.9f};
const RumbleWaveRecord RUMBLE_NO_WAVE    = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};

const RumbleWaveRecord RUMBLE_GRIP_ROAD     = {20.0f, 0.01f, 0.075f, 0.0f, 28.0f, 0.02f, 0.16f, 1.0f};
const RumbleWaveRecord RUMBLE_GRIP_WET      = {12.0f, 0.01f, 0.07f, 0.0f, 16.0f, 0.01f, 0.13f, 1.0f};
const RumbleWaveRecord RUMBLE_GRIP_CONCRETE = {30.0f, 0.015f, 0.075f, 0.0f, 40.0f, 0.03f, 0.16f, 1.0f};
const RumbleWaveRecord RUMBLE_GRIP_SEAMS    = {6.0f, 0.0f, 0.0f, 0.0f, 9.0f, 0.03f, 0.0f, 1.0f};  // slow joints under concrete
const RumbleWaveRecord RUMBLE_GRIP_METAL    = {45.0f, 0.02f, 0.075f, 0.0f, 55.0f, 0.03f, 0.15f, 1.0f};
const RumbleWaveRecord RUMBLE_GRIP_KERB     = {35.0f, 0.03f, 0.075f, 0.0f, 45.0f, 0.06f, 0.16f, 1.0f};
const RumbleWaveRecord RUMBLE_GRIP_OFFROAD  = {10.0f, 0.03f, 0.075f, 0.0f, 14.0f, 0.06f, 0.16f, 1.0f};
const RumbleWaveRecord RUMBLE_GRIP_ROUGH    = {30.0f, 0.04f, 0.075f, 0.0f, 40.0f, 0.06f, 0.16f, 1.0f};
const RumbleWaveRecord RUMBLE_GRIP_WATER    = {6.0f, 0.01f, 0.07f, 0.0f, 8.0f, 0.02f, 0.11f, 1.0f};

const RumbleSurfaceWaves RumbleUG2SurfaceWaves[kSurfaceClassCount] = {
    // tarmac: no road texture
    {{RUMBLE_NO_WAVE, RUMBLE_NO_WAVE, RUMBLE_NO_WAVE, RUMBLE_NO_WAVE}, 0, {}, 0, {RUMBLE_NO_WAVE, RUMBLE_NO_WAVE, RUMBLE_GRIP_ROAD, RUMBLE_NO_WAVE}, 4},
    // kerb: the hits are events, no roll
    {{RUMBLE_NO_WAVE, RUMBLE_NO_WAVE, RUMBLE_NO_WAVE, RUMBLE_NO_WAVE}, 0, {}, 0, {RUMBLE_NO_WAVE, RUMBLE_NO_WAVE, RUMBLE_GRIP_KERB, RUMBLE_NO_WAVE}, 4},
    // off-road: a steady heavy roll, and on the light motor a grain with a slow roll wave over it, all growing with
    // speed
    {{{0.0f, 0.0f, 0.30f, 0.0f, 0.0f, 0.0f, 0.75f, 30.0f},
      RUMBLE_NO_WAVE,
      {18.0f, 0.05f, 0.25f, 0.0f, 32.0f, 0.20f, 0.45f, 30.0f},
      {8.0f, 0.03f, 0.0f, 0.0f, 14.0f, 0.15f, 0.0f, 30.0f}},
     4, {}, 0, {RUMBLE_NO_WAVE, RUMBLE_NO_WAVE, RUMBLE_GRIP_OFFROAD, RUMBLE_NO_WAVE}, 4},
    // rough: a quick rattle on the light motor only
    {{RUMBLE_NO_WAVE, RUMBLE_NO_WAVE, {25.0f, 0.05f, 0.28f, 0.0f, 45.0f, 0.25f, 0.45f, 30.0f}, RUMBLE_NO_WAVE}, 4, {}, 0,
     {RUMBLE_NO_WAVE, RUMBLE_NO_WAVE, RUMBLE_GRIP_ROUGH, RUMBLE_NO_WAVE}, 4},
    // water: a steady heavy drag; a light hiss and the slow wave of the water on the light motor
    {{{0.0f, 0.0f, 0.30f, 0.0f, 0.0f, 0.0f, 0.85f, 30.0f},
      RUMBLE_NO_WAVE,
      RUMBLE_WATER_HISS,
      {3.0f, 0.03f, 0.0f, 0.0f, 5.0f, 0.15f, 0.0f, 30.0f}},
     4, {}, 0, {RUMBLE_NO_WAVE, RUMBLE_NO_WAVE, RUMBLE_GRIP_WATER, RUMBLE_NO_WAVE}, 4},
    // wet road, concrete, metal: no road texture, only their own tyre feel
    {{RUMBLE_NO_WAVE, RUMBLE_NO_WAVE, RUMBLE_NO_WAVE, RUMBLE_NO_WAVE}, 0, {}, 0, {RUMBLE_NO_WAVE, RUMBLE_NO_WAVE, RUMBLE_GRIP_WET, RUMBLE_NO_WAVE}, 4},
    {{RUMBLE_NO_WAVE, RUMBLE_NO_WAVE, RUMBLE_NO_WAVE, RUMBLE_NO_WAVE}, 0, {}, 0, {RUMBLE_NO_WAVE, RUMBLE_NO_WAVE, RUMBLE_GRIP_CONCRETE, RUMBLE_GRIP_SEAMS}, 4},
    {{RUMBLE_NO_WAVE, RUMBLE_NO_WAVE, RUMBLE_NO_WAVE, RUMBLE_NO_WAVE}, 0, {}, 0, {RUMBLE_NO_WAVE, RUMBLE_NO_WAVE, RUMBLE_GRIP_METAL, RUMBLE_NO_WAVE}, 4},
};
