# 01: Motor calibration tool

**What to build:** A standalone console program, built alongside the tests, that lets the player find where each of their pad's motors starts to spin. See the spec's "Calibration tool" decision.

**Blocked by:** None (can start immediately).

**Status:** resolved

- [x] New console project in `src/NFSU2_Rumble.sln`, built with the solution (Win32, v143), linking only XInput: no game, no Windows.Gaming.Input, no ini
- [x] Drives one XInput pad (the first connected one, or a slot given on the command line)
- [x] Steps one motor at a time (heavy, then light) through low levels, e.g. 0-40 % in small steps, each held long enough to feel, with silence between steps, and prints each level as it plays
- [x] Motors are always zeroed on exit, including Ctrl+C
- [x] Short usage note in `docs/tooling.md` or the README's build section saying what it is and how to read the result (the floor constants in the core come from it)
- [x] No automated tests (manual measuring tool, per spec)

## Comments

- 2026-10-18 (branch `ticket/01-calibration-tool`): added `src/NFSU2_Rumble_Calibrate/` (Calibrate.cpp + vcxproj, Win32/v143, links only `xinput.lib`) to the solution; it builds to `build\<Config>\NFSU2_Rumble_Calibrate.exe`. Usage `NFSU2_Rumble_Calibrate.exe [pad]` (0-3, default first connected). Steps heavy then light motor 2-40 % in 2 % steps, 1.5 s hold, 1 s silence, printing each level. Motors zeroed via a console ctrl handler (Ctrl+C, Ctrl+Break, window close) and `atexit`. Usage note in the README's build section. No automated tests, per spec; full solution builds and all existing tests pass. Not run against a real pad by the agent (only argument handling checked); the measurement itself is for the player.

**2026-10-18, orchestrator.** Tool shipped on `feature/rumble-feel`. Still open for the maintainer: run it on the pad and replace the provisional `RUMBLE_MOTOR_FLOOR` values in `src/inc/RumbleCore.h` (the countdown hum and Baseline levels sit just above the provisional light floor, see tickets 05 and 07).

**2026-10-18, calibration result.** The maintainer ran the tool on their pad: both motors make sound from 2 %; the heavy motor is a clear rumble from 10 %; the light motor shimmers below about 20 % and is a rumble from there. `RUMBLE_MOTOR_FLOOR` is now {0.10f, 0.08f}: heavy from the measurement, light kept at 8 % because the sub-20 % shimmer is the intended faint hiss (Baseline, countdown hum, redline hint keep their levels). The off-road and water heavy roll now starts at offset 0.30 (12 %, just over the new heavy floor) instead of 0.50. Spec motor-floor line and `gc-rumble.md` §8.1 updated.
