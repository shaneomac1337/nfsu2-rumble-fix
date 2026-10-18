# 07: Rough ground and the light-motor Baseline

**What to build:** The spec's "Rough ground" decision. Off-road and water: the heavy channel becomes a steady speed-scaled level (no wave); the wave and grain move to the light channels. Rough: no heavy channel, light-motor rattle only. Tarmac and kerb roll: the light-motor Baseline only, fading to nothing as the car slows to a stop. Surface data lives in `src/inc/RumbleSurfaces.h`; the mixing in `RumbleEffects::MixSurfaces`.

**Blocked by:** 02

**Status:** ready-for-agent

- [x] Cruising on tarmac: heavy = 0, light small and non-zero (at or above the light floor)
- [x] Standstill outside the countdown: both motors 0; slowing to a stop fades the Baseline to 0
- [x] Off-road at speed: steady heavy level over several ticks (no wave), growing with speed; light carries the grain
- [x] Water: steady heavy drag
- [x] Rough: heavy = 0, light > 0
- [x] Old surface tests updated, not deleted

## Comments

- 2026-10-18 (branch `ticket/07-rough-ground`): data-only change in `src/inc/RumbleSurfaces.h`; `MixSurfaces` needed no code change (its standstill fade plus the motor floor give the fade-to-0). Baseline light offset 0.20 -> 0.25 (8-10 % on the motor, just over the 8 % light floor; felt from about 4.5 m/s up). Off-road/water heavy: constant offset from 0.5 (20 %, the heavy floor) rising with speed; off-road light = grain (ch 2) + the old slow roll wave (ch 3); water light = Baseline + slow 3-5 Hz wave; rough = light rattle only. Tests in `tests/RumbleSurfaceTests.cpp`: the `Loud()` helper from ticket 02 is gone, the baseline tests assert the default-settings behaviour; new tests for cruising, slowing to a stop, off-road, water and rough. Kerb roll isn't asserted on its own because the kerb surface knocks continuously (events, not roll). Levels are starting points: retune once the calibration measures the real floors.
