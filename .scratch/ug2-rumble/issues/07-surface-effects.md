# 07: Surface effects

**What to build:** The pad tells the player about the road: bumps and landings, kerbs, off-road surfaces and a faint baseline, shaped after the GameCube envelopes.

**Blocked by:** 06, 02.

**Status:** ready-for-human

- [x] Bumps and landings detected from wheel-load spikes, played as pulses scaled by the size of the spike and by the Surface setting
- [x] Kerbs felt as a quick run of hits, using the surface id resolved in tickets 02 and 04
- [x] Off-road surfaces (grass, dirt, gravel) play a rougher texture than tarmac, scaled by speed
- [x] The baseline is always present while driving and never louder than any event
- [x] Pulse and texture shapes follow the matching GC envelopes; deviations are noted in the research note
- [x] Host tests cover load-spike detection, the kerb and off-road textures, the baseline ceiling, ducking under an impact, and fatigue fade
- [ ] Verified in game on kerbs, jumps, grass and plain tarmac

## Comments

### Implementation (branch `ticket/07-surface`)

- `src/inc/RumbleSurfaces.h`: the one id→class table (`RumbleUG2SurfaceClasses`, ids from the game's surface table at `0x800F78`, see `docs/research/car-snapshot.md` §6) and the per-class road roll handed to the core (`RumbleUG2SurfaceWaves`). Every row is **unconfirmed**. Kerb = ROUGH_ROAD (10) and pavement kerb = SIDEWALK (16) are guesses: the game has no kerb surface. The FF's "id 13 above 23 m/s" case is PUDDLE, not a kerb.
- `RumbleMakeCarSnapshot`: `surface[0..1]` from car+0x394 and `surface[2..3]` from car+0x398 (taken as front and rear). `onGround` comes from the ground bytes car+0x390+i (ticket 10), not from the surface id.
- `RumbleDetectors.h`: `RumbleDetectLoadSpike` (a rise of the summed car+0x370 over a 1 s running level: 0.2 or more is a bump, `rise / 4` from 0.5 up is a landing, 0.15 s minimum gap) and `RumbleDetectKerb` (a run of knocks every 1.4 m on a strip, one knock per axle up or down the pavement).
- `RumblePlayer` hands the surface table to the core. The core now mixes the road roll in the countdown too, so the baseline plays there.
- Deviations from the GC: `docs/research/gc-rumble.md` §8.1, "Surface (ticket 07)".
- Tests: `tests/RumbleSurfaceTests.cpp`, plus two snapshot tests in `tests/RumbleGameTests.cpp`.

### Manual steps (in game, with `Telemetry = 1`)

1. Drive on plain tarmac at 0, 50 and 150 km/h. Stopped, the road plays nothing (only the engine hum); moving, a very faint steady hum gets a little stronger up to 50 km/h. Check the log: on tarmac `surface0`/`surface1` read 1-7. Note the ids for §4 of `docs/research/car-snapshot.md`.
2. Stop and wait in the pre-race countdown: only the engine hum.
3. Drive onto grass, dirt and gravel at 30 and 100 km/h. The pad gets clearly rougher than on tarmac, and rougher with speed. Note the ids (expected 15, 8, 9). Stay off-road for 15 s: the texture fades to about 60 % and comes back after a few seconds on tarmac.
4. Find a kerb or rumble strip (track edges in circuit races) and run along it. Expect a quick run of knocks. Note the ids under it. If it isn't 10, change its row in `RumbleUG2SurfaceClasses`.
5. Mount a pavement at 30 km/h and come back off: nothing is expected (no surface id marks a pavement kerb, fix/idle-rumble). Note the ids under the car, to find one.
6. Take a jump and land. Expect a strong thump on landing, and nothing in the air. In the log, check `load0-3` around the landing (are they impulses near 0 between bumps, or loads?), the `landing` and `bump` columns, and what `surface0/1` read in the air (expected 0).
7. Drive over small bumps and speed humps: light knocks (`bump` = 1), no landings.
8. Hit a wall on gravel: the texture drops under the hit, then comes back.
9. Drive through a puddle at speed (id 13 expected): a slow heavy drag.
10. Check that the axle/side assumption holds: with only the front wheels on grass, `surface0` should change first.
11. Tick the in-game box when 1, 3, 4 and 6 hold.

- 2026-10-17 (implement-spec): Code-side work merged to `feature/ug2-rumble` (bba6cea), including the code-review fixes. The unchecked boxes above need a human: in-game play-testing or live observation (see the manual steps in earlier comments). Set to resolved once they pass.
- 2026-10-17 (fix/idle-rumble): after the first live drive, every road roll fades out at a standstill (full by 5 m/s), and surface 16 is plain road, so the pavement knock is gone; the baseline box above now means "present while the car moves". Manual steps 1, 2 and 5 updated. Wheel loads read 0 in game: ticket 15.
