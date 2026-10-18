/*
// clang-format off
//
//    MIT License
//    Rumble: Copyright (c) 2026 Martin Penkava
//
// clang-format on
*/

// Addresses and offsets: troikoss/nfsu2-re @ 1087484 (MIT), https://github.com/troikoss/nfsu2-re
// (OriginalSymbols.ld, VehicleMover.h, HumanSteeringFeedback.cpp, PauseMenu.h). Checked against speed2.exe v1.2 US in
// Ghidra; see docs/research/car-snapshot.md for which reads back each one.

#include "CarReader.h"

#include <windows.h>

#include <stdint.h>

#include "GameMemory.h"

namespace {

// globals
const uintptr_t kFlowManagerState = 0x8654A4;  // GameFlowManager state (int)
const uintptr_t kGameFlow         = 0x8900D8;  // gameFlow8900D8: pointer, [0] = in-game flow state
const uintptr_t kReplay           = 0x8650B8;  // replay object pointer, [0] != 0 during playback (candidate)
const uintptr_t kRaceStatus       = 0x890118;  // raceStatus890118: pointer, [0] = race stage
const uintptr_t kFrameCounter     = 0x7FB724;  // collisionFrame7FB724, bumped once per main-loop pass
// drag shift timing (ticket 12, docs/research/drag-shift-timing.md)
const uintptr_t kDragFlag         = 0x89E7D8;  // gameFlag89E7D8 (char, 0x89E7A0+0x38); 0x4018F0 ORs it with 0x890108
const uintptr_t kDragFlag2        = 0x890108;  // value890108 (int)
const uintptr_t kDriveShiftGrind  = 0x5C;      // drivetrain: grind start time, IsGrindingGears 0x5ECE20 is > 0
const uintptr_t kDriveShiftBonus  = 0x68;      // drivetrain: shift bonus, GetShiftBonus 0x5ECEA0

// car (MoverModeOwner)
const uintptr_t kCarRaceEntry   = 0x18;
const uintptr_t kCarDriverType  = 0x24;
const uintptr_t kCarMoverType   = 0x28;  // 1 = human
const uintptr_t kCarInput       = 0x30;  // input30 (MoverInput)
const uintptr_t kCarMover       = 0x34;  // mover34
const uintptr_t kCarVelocity    = 0x70;
const uintptr_t kCarSurface     = 0x394;
const uintptr_t kCarSpeed       = 0x42C;
const uintptr_t kCarGear        = 0x434;
const uintptr_t kCarRpm         = 0x440;
// NOS (ticket 09): the nitrous state at car+0x40 (StartNitrous 0x59FAF0, FinishNitrous 0x592500), docs/research/nos.md
const uintptr_t kCarNosLeft  = 0x40 + 0x41C;  // capacity left, ticks
const uintptr_t kCarNosStart = 0x40 + 0x420;  // start tick of the burn, 0 / 0x7FFFFFFF = not burning
// tyres (ticket 10): the car's DrivetrainAuxiliary copy (car+0x40) of each wheel, written by the mover export 0x5A5540
const uintptr_t kCarWheelGround = 0x390;  // 4 bytes, wheel+0x11C; the FF's two surface flags are wheels 0-1
const uintptr_t kCarWheelSlip   = 0x3B4;  // 4 x {slip wheel+0x100, skid wheel+0x104}, stride 8
// wheel loads (ticket 15): each tyre's normal load, wheel+0x164 (SetContact 0x59D160: suspension force x slope factor),
// which PrepareForces 0x5A8280 takes as the grip limit. Not car+0x370: the FF code 0x406460 sums that, but nothing in
// the mover writes it, so it stays 0 (docs/research/car-snapshot.md)
const uintptr_t kCarWheelLoad   = 0x350;

// mover34 (HasPendingShift 0x5ECD70 reads +0x4C, then +0x48)
const uintptr_t kMoverDrivetrain   = 0x4C;  // the drivetrain
const uintptr_t kDrivePendingShift = 0x48;  // != 0 while a shift is pending

// input (MoverInput setters 0x5EB910 / 0x5EB900 / 0x5EB8F0)
const uintptr_t kInputGas       = 0x20C;
const uintptr_t kInputHandBrake = 0x210;
const uintptr_t kInputBrake     = 0x214;

// a pointer global's first int; has = false when the pointer is null
void ReadIndirect(uintptr_t global, bool& has, int& value) {
  uintptr_t p = RumbleAt<uintptr_t>(global, 0);
  has         = p != 0;
  value       = has ? RumbleAt<int>(p, 0) : 0;
}

}  // namespace

bool RumbleReadGlobals(RumbleUG2Globals& globals, unsigned& frame) {
  __try {
    globals.flowManager = RumbleAt<int>(kFlowManagerState, 0);
    ReadIndirect(kGameFlow, globals.hasGameFlow, globals.gameFlow);
    ReadIndirect(kReplay, globals.hasReplay, globals.replay);
    ReadIndirect(kRaceStatus, globals.hasRaceStage, globals.raceStage);
    frame = RumbleAt<unsigned>(kFrameCounter, 0);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return false;
  }
  return true;
}

const void* RumbleReadPlayerCar(const void* steering) {
  __try {
    uintptr_t car = RumbleAt<uintptr_t>((uintptr_t)steering, 0);
    if (!car || RumbleAt<int>(car, kCarMoverType) != 1 || RumbleAt<uintptr_t>(car, kCarRaceEntry) == 0) return NULL;
    return (const void*)car;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return NULL;
  }
}

bool RumbleReadCar(const void* carPtr, RumbleUG2Car& out) {
  uintptr_t car = (uintptr_t)carPtr;
  __try {
    uintptr_t input = RumbleAt<uintptr_t>(car, kCarInput);
    uintptr_t mover = RumbleAt<uintptr_t>(car, kCarMover);
    if (!input || !mover) return false;
    uintptr_t shift = RumbleAt<uintptr_t>(mover, kMoverDrivetrain);
    if (!shift) return false;

    out.driverType   = RumbleAt<int>(car, kCarDriverType);
    for (int i = 0; i < 3; i++) out.velocity[i] = RumbleAt<float>(car, kCarVelocity + 4 * i);
    out.speed        = RumbleAt<float>(car, kCarSpeed);
    out.gear         = RumbleAt<int>(car, kCarGear);
    out.pendingShift = RumbleAt<int>(shift, kDrivePendingShift) != 0;
    out.rpm          = RumbleAt<float>(car, kCarRpm);
    uintptr_t tuning = RumbleAt<uintptr_t>(car, kCarTuning);
    out.maxRpm       = tuning ? RumbleAt<float>(tuning, kTuningMaxRpm) : 0.0f;
    out.gas          = RumbleAt<float>(input, kInputGas);
    out.handBrake    = RumbleAt<float>(input, kInputHandBrake);
    out.brake        = RumbleAt<float>(input, kInputBrake);
    for (int i = 0; i < 4; i++) out.load[i] = RumbleAt<float>(car, kCarWheelLoad + 4 * i);
    out.mass = tuning ? RumbleAt<float>(tuning, kTuningMass) : 0.0f;
    for (int i = 0; i < 2; i++) {
      out.surfaceFlag[i] = RumbleAt<unsigned char>(car, kCarWheelGround + i);
      out.surface[i]     = RumbleAt<int>(car, kCarSurface + 4 * i);
    }
    out.nosStart = RumbleAt<int>(car, kCarNosStart);
    out.nosLeft  = RumbleAt<int>(car, kCarNosLeft);
    for (int i = 0; i < 4; i++) {
      out.ground[i] = RumbleAt<unsigned char>(car, kCarWheelGround + i);
      out.slip[i]   = RumbleAt<float>(car, kCarWheelSlip + 8 * i);
      out.skid[i]   = RumbleAt<float>(car, kCarWheelSlip + 8 * i + 4);
    }
    // the drivetrain is `shift` (*(car+0x34)+kMoverDrivetrain); car+0x28 == 1 is already checked by RumbleReadPlayerCar
    out.dragRace   = RumbleAt<char>(kDragFlag, 0) != 0 || RumbleAt<int>(kDragFlag2, 0) != 0;
    out.shiftBonus = RumbleAt<float>(shift, kDriveShiftBonus);
    out.gearGrind  = RumbleAt<float>(shift, kDriveShiftGrind) > 0.0f;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return false;
  }
  return true;
}
