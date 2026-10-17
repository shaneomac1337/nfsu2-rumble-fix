# 12: Drag shift-timing cue

**What to build:** In drag races, a Perfect or Missed shift gives a short cue, and no other shift does.

**Blocked by:** 08.

**Status:** ready-for-human

- [ ] The game's Perfect/Missed shift signal found, confirmed in a drag race and written up
- [x] A short shift-timing cue plays on Perfect or Missed only, distinct from the normal gear knock
- [x] Host tests cover a cue on each of the two signals and no cue on a normal shift
- [ ] Verified in game in a drag race
- [ ] If no reliable signal exists, the cue is left out and the write-up says why

## Comments

Implemented on `ticket/12-shift-cue`. RE write-up: `docs/research/drag-shift-timing.md`. Host tests: `tests/RumbleShiftCueTests.cpp`.

- Signal found statically (PC `speed2.exe` checked against the GC symbols): the drag HUD `0x4C7090` prints "Perfect Shift!" when the gear changes with the drivetrain's shift bonus (`*(*(car+0x34)+0x4C)+0x68`, `GetShiftBonus 0x5ECEA0`) above 0.5, and "Missed Shift!" when `IsGrindingGears 0x5ECE20` (drivetrain `+0x5C > 0`) turns true. The bonus is only written in drag races (flags `0x89E7D8` / `0x890108`, `0x4018F0`). Texts resolved from `LANGUAGES\English.bin`.
- Detector `RumbleDetectShiftTiming` (`src/inc/RumbleDetectors.h`): Perfect on an upshift with bonus > 0.5, Miss on the grind's rising edge, drag races only. Good, Short and Over Rev stay silent; downshifts never cue. The gear knock still plays; the cue is the core's existing Perfect / Miss pulse on top of it.
- Reader: `dragRace`, `shiftBonus`, `gearGrind` in `RumbleUG2Car`, read in `CarReader.cpp`. Telemetry: three new columns between `raceStage` and `driverType` (the other tickets' tests pin the line's tail).
- First box: found and written up; the "confirmed in a drag race" part stays open. Last box does not apply: a signal exists.

### Manual steps (drag race, `Telemetry = 1`, manual gearbox)

1. Start a drag race. In the CSV, `dragRace` is 1 from the grid on; in a circuit race and in free roam it is 0.
2. Shift up near the optimal RPM until the HUD says "Perfect Shift!". On that tick `gear` goes up, `shiftBonus` is 0.850 or 1.000, `shiftCue` is `perfect`, and the pad gives the light double tap on top of the normal knock.
3. Shift early ("Short Shift!", `shiftBonus` 0.000), a little early ("Good Shift!", 0.500) and late ("Over Rev!", -1.000): only the knock, `shiftCue` stays `none`.
4. Get a "Missed Shift!" (a shift the gearbox refuses): `gearGrind` is 1 for about half a second, `shiftCue` is `miss` once on its first tick, and the pad gives the rough buzz on both motors (and RT with impulse triggers). No gear change, no knock.
5. Downshift right after a Perfect Shift: no cue.
6. A circuit race with a manual gearbox: shifting never gives a cue, whatever the timing.
7. Record anything that disagrees with `docs/research/drag-shift-timing.md` §6 (open questions) there.

- 2026-10-17 (implement-spec): Code-side work merged to `feature/ug2-rumble` (bba6cea), including the code-review fixes. The unchecked boxes above need a human: in-game play-testing or live observation (see the manual steps in earlier comments). Set to resolved once they pass.
