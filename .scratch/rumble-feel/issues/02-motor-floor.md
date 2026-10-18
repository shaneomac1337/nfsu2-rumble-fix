# 02: Motor floor in the mixer

**What to build:** The per-motor floor from the spec's "Motor floor" decision, applied to the final level in `RumbleMixer` after Intensity, motor scales, category scales, ducking and fatigue. Below the floor the motor outputs 0; at or above it the level passes unchanged. Two hidden core constants with the provisional values (about 20 % heavy, about 8 % light) until the calibration (ticket 01) replaces them. Triggers are not floored. Mind `SwapMotors`: the floor belongs to the physical motor.

**Blocked by:** None (can start immediately).

**Status:** ready-for-agent

- [x] Tests through `RumbleEffects::Update`: any non-zero motor output is at or above that motor's floor; lowering Intensity makes a weak effect drop to 0 instead of going under the floor; a fading effect cuts to 0 once it passes under the floor
- [x] Trigger levels are unaffected by the floor
- [x] Telemetry keeps logging the final levels (after the floor) — verify, no change expected
- [x] Existing tests that relied on sub-floor levels are updated to the new behaviour, not deleted

## Comments

- 2026-10-18 (branch `ticket/02-motor-floor`): `RUMBLE_MOTOR_FLOOR[2] = {0.20f, 0.08f}` in `RumbleCore.h`, applied in `RumbleMixer::Resolve` after the swap (so it follows the physical motor) via `ApplyFloor`. Triggers untouched. Telemetry logs `RumbleDevice::Sent()`, which is after the floor: no change needed. New tests in `RumbleCoreTests.cpp` (non-zero >= floor across scenarios and an Intensity sweep, Intensity drop-out, fading hit cut, SwapMotors, triggers unfloored). Updated tests: NOS sustain and the device tests now look at the light motor (the sustain's 15 % heavy share is under the floor); ducking turns settings up; engine and tarmac-baseline tests assert silence at the defaults and use turned-up settings for the RPM / speed mechanism; slide and Tyres-scale tests use stronger slides; Tyres-scale tolerance is now the pad's 1 % step.
  - Open, for later tickets: at the default settings the engine (idle hum included, also in the countdown) and the tarmac baseline are now completely silent, since both sit under both floors. Tickets 05 (redline hint / countdown hum retune) and 07 (baseline) need to bring them back above the light floor.
- 2026-10-18 (branch `fix/rumble-feel-review`, 3677146): review finding T1. Tests no longer read `RUMBLE_MOTOR_FLOOR`. `tests/RumbleTestFloor.h` (`RumbleTestMotorFloor`, `RumbleOffOrAboveFloor`) finds each motor's floor through `RumbleEffects::Update` by bisecting Intensity on a full hit, and replaces the duplicated `OffOrAboveFloor` / `AtOrAboveFloor`. The swap test picks a hit halfway between the two discovered floors; the "felt all the way through" checks became "never 0". `ApplyFloor` takes the floor as a motor level now.
