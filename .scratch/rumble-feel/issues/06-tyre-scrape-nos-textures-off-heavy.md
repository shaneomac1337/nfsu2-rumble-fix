# 06: Continuous textures off the heavy motor

**What to build:** The spec's "Motor roles" decision for the tyre, scrape and NOS textures: wheelspin, lockup (drop the heavy-motor stutter), slides (including the per-surface skid wave, moved to the light motor), barrier scrape and NOS sustain lose their heavy-motor share and keep or gain their light-motor and trigger share. The NOS kick stays a heavy pulse. Trigger layout and pedal coupling unchanged.

**Blocked by:** 02

**Status:** ready-for-agent

- [x] Wheelspin, lockup, slides, scrape and NOS sustain each give heavy = 0 and light > 0 (at or above the light floor at a typical strength)
- [x] NOS kick still gives heavy > 0
- [x] Trigger outputs for these effects unchanged
- [x] Old heavy-texture tests updated, not deleted

## Comments

- 2026-10-18, branch `ticket/06-textures-off-heavy` (8b9a43b): `MixTyres` drops the heavy share of lockup (stutter and its phase removed), wheelspin and slides; the per-surface skid wave now plays on the light motor (max of wave and slide hiss). Scrape and NOS sustain lose their heavy share; NOS kick untouched; `MixTriggers` untouched. New core test drives all five textures at default and at maximum ini settings: heavy stays 0, light stays at or above the light floor. Updated "full lockup" (heavy 0) and "an impact ducks the textures" (now on the light motor, as the sustain no longer has a heavy share) plus stale comments in the NOS tests. `RumbleSurfaces.h` untouched: the UG2 table has no skid records (`skidChannels` 0), so the skid wave only plays with a table that supplies one.
