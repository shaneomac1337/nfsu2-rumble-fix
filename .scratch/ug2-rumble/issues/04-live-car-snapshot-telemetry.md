# 04: Live car snapshot telemetry

**What to build:** With `Telemetry = 1`, the mod logs a car snapshot and the detected game state every tick, so the offsets from the research are confirmed against real driving before any effect uses them.

**Blocked by:** 03.

**Status:** ready-for-human

- [x] Each tick logs: time, game state (driving, paused, replay, countdown, menus/FE), device, speed, velocity, gear, pending shift, RPM, throttle, the four wheel loads, the surface ids and their flags
- [x] Game memory reads are fault-protected: a bad pointer skips the snapshot instead of crashing
- [x] The log stays usable: one line per tick, a header with the column names, flushed regularly
- [ ] A test drive confirms each field changes as expected (accelerate, shift, brake, hit a wall, jump, kerb, grass), and each field is marked confirmed or wrong in the research note
- [ ] The game-state detection matches the spec's rules when paused, in a replay, in the countdown and in the garage
- [ ] Surface ids seen on known surfaces are recorded, to resolve their meanings (especially 13)

## Comments

- **Built (ticket 04 agent).** Branch `ticket/04-telemetry`. Nothing is played yet; the tick only samples and logs.
  - Pure, host-tested (`tests/RumbleGameTests.cpp`): `src/inc/RumbleGame.h` with `RumbleClassifyGameState` (the gates of `docs/research/pc-tick-hook.md` 4.2: menus, then paused, then replay, then countdown, else driving), `RumbleFrameGate` (first call per car and frame, keyed on the main-loop counter `*0x7FB724`), `RumbleMakeCarSnapshot` (raw car into the core's `RumbleCarSnapshot`), and the telemetry header, line and flush rule. `RumbleTelemetryPathFor` is in `RumbleConfig.h`.
  - Game-touching: `src/NFSU2_Rumble/CarReader.cpp` reads the globals, the player car and its fields, each under `__try/__except`; any null or bad pointer returns false and the tick skips the snapshot. `OnTick` in `dllmain.cpp` wires it together and writes the CSV.
  - Offsets and their static evidence, per field, with status **unconfirmed (static)**: `docs/research/car-snapshot.md`. New from Ghidra: the gear is `0 R, 1 N, 2 = first` (HUD table `0x7F66A4`); the live RPM is taken from `car+0x440`, not `*(car+0x968)+0x58`; brake and handbrake candidates at input `+0x214`/`+0x210`.
  - Host check (scratch exe, not in the repo): a fake car at the UG2 offsets reads back into the expected CSV line; a bad steering, car or input pointer returns "skip"; an AI car (`+0x28 != 1`) is ignored; reading the globals in a process without the game returns false instead of crashing.
  - 73 doctest cases pass in Debug and Release.
- **Manual test drive for the open boxes (human, needs the game).** Game: PC v1.2 US `SPEED2.EXE` with XtendedInput 2.7 and Widescreen Fix.
  1. Build Release. Copy `build\Release\NFSU2_Rumble.asi` and `data\NFSU2_Rumble.ini` into `scripts`. Set `Telemetry = 1`.
  2. Start the game. `scripts\NFSU2_Rumble.log` should say `hooked` and then `telemetry: ...\NFSU2_Rumble_telemetry.csv`. There should be no `snapshot skipped` line during normal play; if there is one, note when it appeared.
  3. Start a quick circuit race on a track with kerbs and grass. Note the wall-clock time at each step below, so the CSV rows can be found (the `time` column is seconds since boot; the first row's `time` is the race load).
  4. **Countdown.** During the flyby and the 3-2-1, `state` should be `countdown` and `raceStage` 1, 2 or 3. At green it should switch to `driving` with `raceStage` 4. Rev the engine during the countdown: `rpm` and `gas` rise.
  5. **Accelerate** from standstill through every gear with a manual gearbox: `speed` and `speed42C` rise together, `gear` steps 2, 3, 4... (raw: 2 = first), `pendingShift` blinks to 1 around each change, `rpm` climbs and drops at each shift.
  6. **Reverse**: `gear` 0, `speed42C` negative, `speed` positive.
  7. **Brake** hard, then pull the **handbrake**: `brake` and `handBrake` go to 1 in turn. If they swap, the two offsets are swapped.
  8. **Hit a wall** at speed: `speed` drops by several m/s within a few rows.
  9. **Jump** (a ramp or a crest), then land: the four `load` columns change on take-off and spike on landing.
  10. **Kerb**: drive the left wheels over a kerb, then the right wheels, then the front only: note `surface0`/`surface1` and the flags each time (does 13 appear? which column follows which wheel?).
  11. **Grass, dirt, gravel, tarmac**: hold the car on each for a few seconds and note the ids.
  12. **Pause** (Esc): offline, rows should stop (the tick doesn't fire); if rows appear, `state` should be `paused` with `gameFlow` 6. Resume: `driving` again.
  13. **Replay**: after the race, watch the instant replay. Rows (if any) should say `replay` with a non-zero `replay` column. If they say `driving`, the replay flag `**0x8650B8` is wrong: note the `replay` column during the replay and during live driving.
  14. **Garage / FE car preview / menus**: no rows should be written (the tick doesn't fire). Any row there must say `menus`.
  15. **Free roam**: drive a minute in the city. `state` should be `driving`; note the `raceStage` value.
  16. Check the CSV opens in a spreadsheet: one header, every row the same number of columns, and rows appear while the game runs (flush every 0.5 s).
  17. Mark each field in `docs/research/car-snapshot.md` confirmed or wrong, fill the surface table there, and tick the boxes: box 4 from steps 5-11, box 5 from 4 and 12-15, box 6 from 10-11.
- **Left open.** Boxes 4, 5 and 6 need the drive. `driverType` 2 rows (autopilot after the finish?) would show which tick the frame gate keeps; both calls carry the same car, so either is fine.

- 2026-10-17 (implement-spec): Code-side work merged to `feature/ug2-rumble` (bba6cea), including the code-review fixes. The unchecked boxes above need a human: in-game play-testing or live observation (see the manual steps in earlier comments). Set to resolved once they pass.
