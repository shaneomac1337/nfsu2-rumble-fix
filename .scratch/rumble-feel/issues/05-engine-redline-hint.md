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
- 2026-10-18 (branch `fix/rumble-feel-review`, 3677146): review findings S2 and S3. The hint's low end (12 %) fell under the light floor after the fatigue fade; the fade now stops at the floor (see ticket 07), so a held redline and a long countdown stay felt and the thin countdown margin above no longer matters. Story 2: the hint is silent in a stopped car (`RUMBLE_REDLINE_MIN_SPEED = 1.0` m/s: revving at the lights, a burnout) outside the countdown. The engine constants are single light-motor values now (`RUMBLE_ENGINE_IDLE` / `RUMBLE_ENGINE_TOP`), and the "idle hum" wording is gone from code and test names. New tests: the hint just into its range lasts 12 s; a stopped car at the redline is silent even turned all the way up.
