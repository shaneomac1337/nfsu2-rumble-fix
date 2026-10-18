# 02: Motor floor in the mixer

**What to build:** The per-motor floor from the spec's "Motor floor" decision, applied to the final level in `RumbleMixer` after Intensity, motor scales, category scales, ducking and fatigue. Below the floor the motor outputs 0; at or above it the level passes unchanged. Two hidden core constants with the provisional values (about 20 % heavy, about 8 % light) until the calibration (ticket 01) replaces them. Triggers are not floored. Mind `SwapMotors`: the floor belongs to the physical motor.

**Blocked by:** None (can start immediately).

**Status:** ready-for-agent

- [ ] Tests through `RumbleEffects::Update`: any non-zero motor output is at or above that motor's floor; lowering Intensity makes a weak effect drop to 0 instead of going under the floor; a fading effect cuts to 0 once it passes under the floor
- [ ] Trigger levels are unaffected by the floor
- [ ] Telemetry keeps logging the final levels (after the floor) — verify, no change expected
- [ ] Existing tests that relied on sub-floor levels are updated to the new behaviour, not deleted
