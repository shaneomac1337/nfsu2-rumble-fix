# UG2 drag shift timing: the Perfect / Missed Shift signal

Ticket 12. Static RE only: `speed2.exe` v1.2 US in Ghidra (`D:\GhidraProjects\NFSU2`), cross-checked against the GameCube `Speed.elf` with symbols (`NFSU2_GC`, opened from a copy because the project was locked). Names in *italics* are GC symbols; PC addresses are this build. Every row is **unconfirmed (static)** until a drag race is logged with `Telemetry = 1`.

## 1. Result

The game rates every drag upshift itself, and the drag HUD prints the rating. Two drivetrain fields carry it:

| Signal | PC location | PC reader | GC name |
|---|---|---|---|
| Shift bonus | drivetrain `+0x68` (float), drivetrain = `*(*(car+0x34)+0x4C)` | `0x5ECEA0` (returns 0 unless `car+0x28 == 1`) | *Car::GetShiftBonus*, *DriveTrain+0x68* |
| Gear grind | drivetrain `+0x5C` (float, a start time), grinding while `> 0` | `0x5ECE20` | *Car::IsGrindingGears* |
| Drag race | `*(char*)0x89E7D8 \|\| *(int*)0x890108` | `0x4018F0` (on `0x89E7A0`, so `+0x38` = `0x89E7D8`) | the r13 flags *CheckPerfectShift* tests |

The drivetrain pointer is the same one `HasPendingShift 0x5ECD70` uses (`+0x48`, already in the snapshot), and the GC *DriveTrain* layout matches the PC one at every offset used here (`+0x38` desired gear, `+0x3C` gear, `+0x44` clutch state, `+0x48` pending, `+0x5C`, `+0x60`, `+0x64`, `+0x68`, `+0x6C`).

## 2. How the bonus is set

- **Shift request**: `0x5AA960` (*DriveTrain::SetDesiredGear*). On an upshift from a gear above reverse it calls `0x5A1700` (*CheckPerfectShift*), which, only when the drag flags are set and the gear is at most the desired one, stores `0x594F20(rpm, gear, committed = 1)` into `+0x68`.
- **Rating**: `0x594F20` (*GetPotentialShiftBonus*). `diff = optimalShiftRpm[gear] (+0x84 + 4·gear) − rpm`, `range = PerfectShiftMaxRPMDiff[class][gear] (0x7FBF60) · drivetrain+0xE4`, `k = 0.95` (`0x7FBF5C`):
  - `range <= 0` → 0.
  - over the optimal RPM: by less than `(1 − k)·range` → **1.0**; further → **−1.0**.
  - under it: `b = 1 − diff / (k·range)`; `b <= 0` → **0**; committed: `b < 0.5` → **0.5**, else **0.85** (`0x7A1D3C`).
- **Reset**: `0x5A1400` (*DriveTrain::ComputeAuxiliaries*). With the clutch engaged and `+0x68 > 0` it stamps `+0x64` with the sim clock (`hudClock86518C · _worldTickScale`), gives a torque boost that fades over `_drivetrainAdjustmentDuration` (GC 0.5 s), then zeroes `+0x68` and `+0x64`. A bonus of 0 or −1 is not reset; it is overwritten on the next upshift request.

## 3. How the gear grind is set

In `0x5AA960`, with the drivetrain in mode `+0x60 == 3` and the clutch not disengaged (`+0x44 != 1`), a shift request is refused: `+0x48` (pending) is cleared, the gear stays, and `+0x5C` gets the sim clock. `0x5A1400` cuts the engine torque while `+0x5C > 0` and zeroes `+0x5C` after `_drivetrainTimerLimit` (GC 0.45 s). So the grind is a short window, and a new one needs a new refused shift.

## 4. What the drag HUD shows

`0x4C7090` (*DragTachometer::Update*, built by `0x4F6500` and chosen in `0x4F8BF0` by the drag flags) prints into its `ShiftMessage` object. The language hashes resolve in `LANGUAGES\English.bin` (chunk `0x39000`, `(hash, offset)` table from byte 28, strings at `8 + header[3]`):

| Condition (on the tick the gear field `car+0x434` changes) | Hash | English text |
|---|---|---|
| `0.5 < bonus <= 1` | `0x0598B065` | **Perfect Shift!** |
| `0 < bonus <= 0.5` | `0x27D2DD45` | Good Shift! |
| upshift, race stage 4, `bonus == 0` | `0x2303D76C` | Short Shift! |
| upshift, race stage 4, `bonus < 0` | `0x27D75CD8` | Over Rev! |
| `IsGrindingGears` turns true (no gear change needed) | `0x75941DC1` | **Missed Shift!** |

The normal tachometer (`0x4F5100`) also looks up `PerfectShift` and `MissedShift` HUD objects, but only the drag tach drives the message.

## 5. The detector (`RumbleDetectShiftTiming`, `src/inc/RumbleDetectors.h`)

- Only while the drag flags are set, on live ticks no more than 0.25 s apart, and only for raw gears 0–8.
- **Perfect**: the raw gear goes up and the bonus is above 0.5, i.e. exactly when the HUD prints "Perfect Shift!". A downshift never cues, even with a stale bonus still stored.
- **Miss**: the gear grind's rising edge, i.e. when the HUD prints "Missed Shift!".
- Good, Short and Over Rev stay silent: the spec's cue is for Perfect and Missed only. The normal gear knock (ticket 08) still plays on every gear change; the cue plays on top of it with its own shape (`PerfectShiftPoints`, `MissShiftPoints` in `RumbleCore.h`).
- Telemetry logs `dragRace, shiftBonus, gearGrind` between `raceStage` and `driverType`, and the cue in `shiftCue`.

## 6. Open (needs a drag race)

- The drag flags: are they set in every drag race (career, quick race), and never elsewhere? The detector trusts them.
- The bonus values seen per shift against the HUD message, and that the gear field changes on the same tick the HUD rates the shift.
- Mode `+0x60 == 3` (the only mode that grinds): whether it is the drag manual gearbox, and whether an automatic gearbox ever grinds.
- The clock behind `+0x5C`: if it can be 0 at the moment of a grind (sim clock at 0), that grind is not seen. Unlikely mid-race.
