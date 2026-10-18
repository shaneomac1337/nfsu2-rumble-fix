# 07: Rough ground and the light-motor Baseline

**What to build:** The spec's "Rough ground" decision. Off-road and water: the heavy channel becomes a steady speed-scaled level (no wave); the wave and grain move to the light channels. Rough: no heavy channel, light-motor rattle only. Tarmac and kerb roll: the light-motor Baseline only, fading to nothing as the car slows to a stop. Surface data lives in `src/inc/RumbleSurfaces.h`; the mixing in `RumbleEffects::MixSurfaces`.

**Blocked by:** 02

**Status:** ready-for-agent

- [ ] Cruising on tarmac: heavy = 0, light small and non-zero (at or above the light floor)
- [ ] Standstill outside the countdown: both motors 0; slowing to a stop fades the Baseline to 0
- [ ] Off-road at speed: steady heavy level over several ticks (no wave), growing with speed; light carries the grain
- [ ] Water: steady heavy drag
- [ ] Rough: heavy = 0, light > 0
- [ ] Old surface tests updated, not deleted
