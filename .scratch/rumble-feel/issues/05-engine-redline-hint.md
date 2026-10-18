# 05: Engine becomes the redline hint; drag flag in the snapshot

**What to build:** The spec's "Engine texture" decision. While driving the engine plays only as the redline hint: light motor only, from about 85 % of the rev range, growing towards the top, silent in drag races. In the countdown it plays the idle hum, retuned so it lands on the light motor or above the heavy floor (implementer's choice; the countdown should still feel alive). `RumbleCarSnapshot` gains a drag-race flag, filled by `RumbleMakeCarSnapshot` from the game layer's existing `dragRace` detection (`src/inc/RumbleGame.h`).

**Blocked by:** 02

**Status:** ready-for-agent

- [x] Driving at mid revs: both motors 0 (no other effects running)
- [x] Driving near the top of the revs: light > 0, heavy = 0
- [x] Near the top in a drag race: light = 0
- [x] Countdown: the idle hum is present (non-zero, at or above the floor)
- [x] `RumbleMakeCarSnapshot` test: the drag flag reaches the snapshot

## Comments

- 2026-10-18 (branch `ticket/05-redline-hint`): `RumbleEffects::MixEngine` now plays, while driving, only the redline hint: light motor, from 85 % of the rev range (`RUMBLE_REDLINE_REVS`), 12 % growing to 25 % at the top, off when `RumbleCarSnapshot::dragRace` is set. The countdown idle hum is back, on the light motor only (14 % at idle to 22 % revving; heavy share 0), sized so it still clears the light floor after the fatigue fade (14 % x 0.6 = 8.4 %). `RumbleCarSnapshot` gains `dragRace` (appended after `maxRpm`), filled in `RumbleMakeCarSnapshot` from `RumbleUG2Car::dragRace`. Ticket 02's engine tests in `RumbleCarEffectsTests.cpp` were reworked to the new behaviour: idle and mid revs silent even turned up, the hint at the default settings (light only), grows and follows the revs, silent in a drag race, Car scale, countdown hum present at the defaults (drag races too), lasts a 12 s countdown, grows when revving with no triggers; plus a snapshot drag-flag test.
  - Open: the countdown hum's margin over the light floor once fatigued is thin (8.4 % vs 8 %). If the calibration raises the light floor, raise `RUMBLE_ENGINE_IDLE[1]` with it (the "lasts the whole countdown" test will flag it). The hint levels are starting points for play-testing.
