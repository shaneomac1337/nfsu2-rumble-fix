// Shared test helper: each motor's floor, found through RumbleEffects::Update alone, never from the core's constants.
// A full-strength hit drives both motors at full on its first tick, scaled by Intensity, so the weakest level a motor
// plays as Intensity goes down is where that motor drops out: its floor.
#pragma once

#include "RumbleCore.h"

// the weakest non-zero level (0-65535) the motor (0 heavy, 1 light) ever plays
inline int RumbleTestMotorFloor(int motor) {
  static int floors[2] = {-1, -1};
  if (floors[motor] >= 0) return floors[motor];

  RumbleCarSnapshot car = {};
  car.state             = kRumbleDriving;
  car.speed             = 20.0f;
  car.nWheels           = 4;
  for (int i = 0; i < 4; i++) car.onGround[i] = true;
  RumbleEvents hit = {};
  hit.impact       = 1.0f;

  // the level is the hit times Intensity, or 0 under the floor: bisect Intensity for the weakest level that plays
  float lo = 0.0f, hi = 1.0f;
  int   weakest = 65535;
  for (int i = 0; i < 40; i++) {
    float          mid = 0.5f * (lo + hi);
    RumbleSettings s;
    s.intensity = mid;
    RumbleEffects fx;
    RumbleLevels  out   = fx.Update(car, hit, 0.0, s);
    int           level = motor == 0 ? out.left : out.right;
    if (level > 0) {
      if (level < weakest) weakest = level;
      hi = mid;
    } else {
      lo = mid;
    }
  }
  floors[motor] = weakest;
  return weakest;
}

// a motor level (0-65535) that is either off or clearly felt: 0, or at or above that motor's floor
inline bool RumbleOffOrAboveFloor(int level, int motor) { return level == 0 || level >= RumbleTestMotorFloor(motor); }
