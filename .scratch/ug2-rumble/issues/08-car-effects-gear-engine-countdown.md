# 08: Car effects: gear knock, engine, countdown

**What to build:** The player feels the car itself: a knock on each gear change, a faint engine texture following RPM, and only engine and baseline during the pre-race countdown.

**Blocked by:** 06.

**Status:** ready-for-human

- [x] A gear change is detected from the gear field changing and plays the knock from the `GearShift` preset (off, low, medium, strong, max; default medium)
- [x] An engine texture follows RPM faintly, scaled by the Car setting
- [x] Only engine and baseline play during the countdown
- [x] Host tests cover the gear edge (up and down, with no knock while the gear is steady), each preset, and the countdown rule
- [ ] Verified in game with manual and automatic shifting and on a race start

## Comments

Implemented on `ticket/08-car-effects`. Host tests: `tests/RumbleCarEffectsTests.cpp`.

- Gear: `RumbleDetectGearShift` in `src/inc/RumbleDetectors.h` sets `gearShift` when the raw gear `car+0x434` changes between two valid values (0 R .. 8 seventh). No knock on the first tick, after a pause, after a gap over 0.25 s, or for an out-of-table value (it is skipped, not compared against). The knock itself is the core's existing `ShiftTick` with the `GearShift` preset.
- Engine: a new Car texture in `RumbleEffects::MixEngine`. Level follows `rpm / maxRpm` over 0.3..0.9 (GC EngineRev range): heavy 0.03 -> 0.10, light 0.02 -> 0.07, times Car, with the usual fatigue fade and ducking. `maxRpm` is new in the snapshot and the raw car: `*(car+0x20)+0x1F8`, the full scale the HUD rev gauge divides by (`0x4c68d0` -> `0x4aa0e0`). 0 (null tuning pointer) means no engine texture. Not added to the telemetry CSV, to keep the shared columns free of conflicts.
- Countdown: the core now plays only the engine there (and the baseline, ticket 07, which belongs below the `// the countdown plays only these` line in `Update`). NOS kick and sustain, the gear knock, the shift-timing cue and every trigger effect are off. Previously NOS sustain and the Car trigger effects leaked through.
- Deviations from the GC are recorded in `docs/research/gc-rumble.md` §8.1; the new field in `docs/research/car-snapshot.md`.

### Manual steps (in game, XtendedInput 2.7 + Widescreen Fix, `Telemetry=1`)

1. Free roam, manual gearbox: shift up through every gear and back down. Each shift gives one short knock on both motors (medium), none while the gear is held. The `gearShift` column is 1 on exactly the shift ticks, and the `gear` column steps by one.
2. Same with the automatic gearbox: each automatic shift knocks once; no knock while cruising in one gear. Watch for a gear that flickers (two knocks within a few ticks) in the log.
3. Shift into reverse and back to first at a standstill: one knock each.
4. Set `GearShift` to 0, 1, 3, 4 in turn (ini, restart): 0 has no knock, 1 is light-motor-free and weak, 4 is a full-power jolt.
5. Engine: idle in neutral, then rev to the limiter. A faint hum is felt at idle and grows a little toward the limiter; it never masks a knock or a hit. Check that the hum's top matches the gauge's needle near the top (the `maxRpm` read): if the hum is already at its top at mid-revs or never grows, `*(car+0x20)+0x1F8` is wrong.
6. Set the Car strength to 0 (once ticket 14 parses it, or in a debug build): engine, knocks and NOS all go silent.
7. Race start: during the countdown, rev the engine. Only the engine hum is felt (the baseline is allowed but silent while the car stands still); pressing NOS or shifting on the grid gives nothing, and the triggers stay quiet. At GO, a shift knocks normally and no knock fires from a gear picked on the grid.
8. Pause, replay, menus: no engine hum.

- 2026-10-17 (implement-spec): Code-side work merged to `feature/ug2-rumble` (bba6cea), including the code-review fixes. The unchecked boxes above need a human: in-game play-testing or live observation (see the manual steps in earlier comments). Set to resolved once they pass.
- 2026-10-17 (fix/idle-rumble): the engine idle hum is halved (1.5 % heavy / 1 % light) after the first live drive felt idle rumble as too strong; step 7 updated.
