# UG2 car snapshot: fields, offsets and status

Date: 2026-10-17. Ticket: `.scratch/ug2-rumble/issues/04-live-car-snapshot-telemetry.md`. Target: NFSU2 PC v1.2 US `speed2.exe` (SHA-256 in `docs/tooling.md`).

**Credit.** The offsets, globals and function names come from [troikoss/nfsu2-re](https://github.com/troikoss/nfsu2-re/tree/1087484d3a96cfa9a2a9e3aeea614b878941e053) at `1087484` (MIT), mainly `OriginalSymbols.ld`, `VehicleMover.h`, `HumanSteeringFeedback.cpp` and `PauseMenu.h`. This note adds the static checks in Ghidra (`D:\GhidraProjects\NFSU2`, `/speed2.exe`), the gear encoding, the live-RPM choice, the pedal setters and the frame counter.

**Status.** Every field is **unconfirmed (static)**: it was read off the code in Ghidra, not watched in a running game. The live test drive in the ticket's comments turns each row into **confirmed** or **wrong**. Code: `src/NFSU2_Rumble/CarReader.cpp` (the reads), `src/inc/RumbleGame.h` (what they mean).

## 1. Car fields

`car = *(void**)HumanSteering` at the entry of `0x406460`. The reader takes it only when `car+0x28 == 1` (human) and `car+0x18 != 0` (race entry), the first two checks the function makes itself.

| Field | Location | Static evidence | Status |
|---|---|---|---|
| Driver type | `car+0x24` (int) | `Car_SetDriverType5EBA30` stores it (`pc-tick-hook.md` 3.3). Logged to tell type 1 from the type-2 double tick; only type 1 rumbles (`RumbleClassifyDriver`) | unconfirmed (static) |
| Velocity | `car+0x70`, 3 floats, m/s | `0x406460` takes `WheelLength(car+0x70)` as its speed for the spring and the 4 m/s jolt | unconfirmed (static) |
| Speed (snapshot) | length of the velocity | the game's own jolt uses this length, so the speed-drop rule matches it | unconfirmed (static) |
| Speed `speed42C` | `car+0x42C` (float, m/s) | pedals `0x407a30` compare it with the reverse speeds and take `ABS()` for the hold speed: a **signed** forward speed. Logged next to the length | unconfirmed (static) |
| Gear | `car+0x434` (int) | HUD `0x4c68d0` maps it through the table at `0x7F66A4`: `-1 A?`, **`0 R`, `1 N`, `2 1st`**, … `8 7th`. The snapshot stores `raw - 1` (R -1, N 0, first 1) | unconfirmed (static) |
| Pending shift | `*(*(*(car+0x34)+0x4C)+0x48) != 0` | `HasPendingShift 0x5ECD70` (human cars only) | unconfirmed (static) |
| RPM | `car+0x440` (float) | pedals `0x407a30` compare it with `*(car+0x20)+0x1F0` (+1000, a redline) and the HUD gauge falls back to it. troikoss's `*(car+0x968)+0x58` (`CarReplayState::rpm58`) is what the gauge reads only when `*(car+0x14)+4 == 1 && *(car+0x14)+0x900 == 0`, so `+0x440` is taken as the live RPM | unconfirmed (static) |
| Rev range (max RPM) | `*(car+0x20)+0x1F8` (float) | the HUD gauge `0x4c68d0` calls `0x4aa0e0(rpm, …, tuning+0x1F0)`, which divides the RPM by `*(param+8)`, i.e. `tuning+0x1F8`, and clamps to 0-1: the gauge's full scale. The GC EngineRev divides by the same offset (`gc-rumble.md` §4). `+0x1F0` itself is the launch-hold limit in the pedals (`+1000`), not the redline. The engine texture (ticket 08) uses `rpm / maxRpm`; not in the telemetry CSV | unconfirmed (static) |
| Throttle | `car->input30` (`car+0x30`) `+0x20C` (float 0-1) | setter `0x5EB910`, called by the pedals with the throttle value | unconfirmed (static) |
| Handbrake | input `+0x210` (float) | setter `0x5EB900`; the pedals pass 1.0 while the start hold is on, otherwise the handbrake input | candidate, unconfirmed (static) |
| Brake | input `+0x214` (float) | setter `0x5EB8F0`; the pedals pass the brake (or throttle when reversing), and `0.5` on an online pause | candidate, unconfirmed (static) |
| Wheel loads ×4 | `car+0x350+4i` (floats, mass × m/s²) | each tyre's normal load `wheel+0x164`, copied by the mover export `0x5A5540`; the grip limit in `PrepareForces 0x5A8280`. Wheel order 0-1 front, 2-3 rear; 0 and 3 are one side, 1 and 2 the other (on the first drives the 0+3 against 1+2 split tracked the front tyres' sideways speed, correlation 0.73-0.76; the snapshot's cornering share). **Not** `car+0x370`, which `0x406460` sums but nothing writes (§4, ticket 15) | unconfirmed (static) |
| Mass | `*(car+0x20)+0x110` (float) | `MoverBody::RefreshParameters 0x59B940` copies it into the body (`+0x164`, inverse at `+0x168`); the impact rumble divides by it (`collision-events.md`). The snapshot divides the wheel loads by `mass × 9.8` | unconfirmed (static) |
| Surface flags | `car+0x390`, `car+0x391` (bytes) | `0x406460` starts FF effect 9 when both are 0 and stops it when either is set. Meaning unknown | unconfirmed (static) |
| Surface ids | `car+0x394`, `car+0x398` (int) | `0x406460` maps ids 8-11 and 15-17 to `SetSurface` levels, and rumbles on id **13** above `_forceFeedbackRumbleSpeed` (23 m/s) | unconfirmed (static); meanings and front/rear vs left/right unknown |
| NOS start tick | `car+0x460` (int; nitrous block `car+0x40`, `+0x420`) | `StartNitrous 0x59FAF0` stores the clock, `FinishNitrous 0x592500` writes 0; 0 or `0x7FFFFFFF` = not burning. The snapshot's `nosEngaged` (ticket 09, `nos.md`) | unconfirmed (static) |
| NOS charge left | `car+0x45C` (int, ticks; nitrous `+0x41C`) | `FinishNitrous` banks the unused charge here. Logged as a sanity check | unconfirmed (static) |
| Drag race | `*(char*)0x89E7D8 \|\| *(int*)0x890108` | `0x4018F0` on `0x89E7A0`; the same two flags pick the drag HUD (`0x4F8BF0`) and gate the shift bonus (`0x5A1700`). Ticket 12, `drag-shift-timing.md` | unconfirmed (static) |
| Shift bonus | drivetrain `*(*(car+0x34)+0x4C)` `+0x68` (float) | `Car::GetShiftBonus 0x5ECEA0`; written by `CheckPerfectShift 0x5A1700` on a drag upshift: 1 / 0.85 Perfect, 0.5 Good, 0 Short, -1 Over Rev | unconfirmed (static) |
| Gear grind | drivetrain `+0x5C` (float) `> 0` | `Car::IsGrindingGears 0x5ECE20`; the drag HUD's "Missed Shift!" | unconfirmed (static) |

Not in the snapshot yet (later tickets): per-wheel slip and skid, wheels on the ground. The core snapshot leaves them at zero, and its `surface[]` at -1 until ticket 07 maps the UG2 ids into a surface table.

## 2. Game state and frame

| Value | Location | Use |
|---|---|---|
| GameFlowManager state | `*(int*)0x8654A4` | `!= 6` → menus (`pc-tick-hook.md` 4) |
| In-game flow | `**(int**)0x8900D8` | null or `!= 4` → paused |
| Replay | `**(int**)0x8650B8` | `!= 0` → replay (candidate) |
| Race stage | `**(int**)0x890118` | 1-2 (fly-by, pre-race) → intro (silent); 3 → countdown; anything else, or a null pointer → driving |
| Frame counter | `*(unsigned*)0x7FB724` (`collisionFrame7FB724`) | `0x57a0e0`, called only from `MainLoop5811C0`, does `++` on it once per pass (next to the `hudClock86518C` update). The two calls of a type-2 car in one world step see the same value, so the frame gate samples the first one |

Order: menus, then paused, then replay, then intro, then countdown, else driving (`RumbleClassifyGameState`). A driving or countdown tick whose car is not driver type 1 then becomes autopilot, silent (`RumbleClassifyDriver`, `pc-tick-hook.md` §3.3). Every row is **unconfirmed (static)**, in particular the replay flag and the race stage in free roam.

## 3. Telemetry log

`Telemetry = 1` writes `<asi name>_telemetry_<YYYYMMDD-HHMMSS>.csv` next to the ASI, a new file per game start: a header, then one line per sampled tick, flushed at least every 0.5 s and on DLL detach. Columns: `time` (QPC s), `frame`, `device`, `state`, the raw globals `flow, gameFlow, replay, raceStage` (`-` for a null pointer), then `driverType, speed, speed42C, vx, vy, vz, gear` (raw), `pendingShift, rpm, gas, brake, handBrake, load0-3, mass, surface0, surface1, surfaceFlag0, surfaceFlag1, nosEngaged, nosStart, nosLeft`. The drag shift timing `dragRace, shiftBonus, gearGrind` (ticket 12) sits between `raceStage` and `driverType`. The last five columns, `outHeavy, outLight, outLT, outRT, outPath`, are what the pad was left at after the tick, in percent, and `triggers` or `xinput`. When a car pointer is bad, the car columns are empty and `NFSU2_Rumble.log` gets one `snapshot skipped` line.

## 4. Live results

First live drives, 2026-10-17 (fix/idle-rumble), XtendedInput 2.7 + Widescreen Fix, a Series pad on the trigger path:

- **Wrong:** `load0-3` (`car+0x370`) read 0.000 for the whole drive, so load-spike bumps and landings never fire. Ticket 15, explained statically below: nothing writes that field; the reader now takes `car+0x350`.
- **Wrong mapping:** surface id 16 (SIDEWALK) came and went every few seconds mid-road at speed (about 9 % of fast frames), so the pavement knock fired about 48 times in 3 minutes at up to 80 %. 16 is now plain road and the pavement knock is gone (§6).
- **Plausible:** `rpm` (850 idle, about 7400 top), `gas`, `gear`, `speed`, `ground0-3`, `slip`, the surface ids 1 (road) and 8 (dirt), `driverType` and the game states.

### Wheel loads (ticket 15, static, 2026-10-18)

Ghidra `D:\GhidraProjects\NFSU2`, `/speed2.exe` (read-only), against troikoss's `Drivetrain.h`, `VehicleMover.h`, `SuspensionArm.cpp` and `PhysicsMoverUpdate.cpp` at `1087484`. The car's `+0x40` block is the mover's `DrivetrainAuxiliary` (§5), so car offset = aux offset + 0x40.

**Why `car+0x370` reads 0.** It is aux `+0x330` (troikoss's `accumulated330`). The only code that writes it is `0x5920B0` (one caller, `0x633EC8`), which zeroes it with the rest of a wheel's state when the wheel's flag changes. The mover export `0x5A5540` fills every per-wheel array around it (aux `+0x2F0` spin, `+0x300`, `+0x310`, `+0x320`, `+0x340`, `+0x350` contact, `+0x354` surface, `+0x364`, `+0x374` slip/skid, `+0x394`) and skips `+0x330`. An instruction search finds no other store to `[reg + 0x330]` or `[reg + 0x370]` on a car. The FF code `0x406460` only reads it, after its own device check, so whether an FF device is present makes no difference: the field is never written in the PC build, and the FF's load jolt (sum > 0.05, ÷ 4) never fires there either.

**The real load: `car+0x350+4i` = aux `wheelLoad310` = `wheel+0x164`.**
- `0x5B0520` (the mover step) calls `DrivetrainWheel::SetContact 0x59D160(contact80, force24)` for each suspension arm (`MoverArm`, mover `+0x28+4i`), passing the arm's spring force `force24`.
- `SetContact` stores `wheel+0x164 = force24 × max(0.3, 4·d − 3)`, `d` a dot product of the contact normal with the wheel frame (the factor is 1 on flat ground and falls to 0.3 on a steep slope), and **0 when the force is not positive** (the wheel off the ground).
- `force24` (`MoverArm::UpdateAfterIntegration 0x5A8790`) = damping × travel rate + (1 + progression × compression) × stiffness × travel + `extra88`, plus anti-roll; 0 without contact. `extra88` is the static preload `VehicleMover::RefreshLoads 0x5AB990` sets: `(mass × bodyGravity + aero downforce) × axle share`, with `bodyGravity` at `0x7FBEF0` = **9.8** and the four shares summing to 1. So at rest on flat ground the four loads sum to `mass × 9.8`.
- `PrepareForces 0x5A8280` uses `wheel+0x164` as the tyre's normal load: the friction limit is `wheel+0x164 × surface grip × tyre grip`. That is what makes it the load and not just a spring value.
- The export `0x5A5540` copies it to aux `+0x310+4i` every step (`FLD [EAX+0x164]` at `0x5A58A1`), in wheel order 0-1 front, 2-3 rear.
- The neighbour `car+0x380+4i` (aux `suspension340`) is the wheel's travel clamped to the spec's rest height minus the ride offset, which `0x5921B0` adds to the wheel render matrix. It is a visual offset that saturates on compression, so it is not a load.

**Scale.** The snapshot divides each load by `mass × 9.8` (`*(car+0x20)+0x110`, the body mass). That gives each wheel's share of the car's weight: 0.25 at rest, a sum of 1 on flat ground, 0 in the air. The ratio is the same whether the mass is in kg or tonnes. The load-spike detector works on this scale; its first thresholds (a bump from 0.2 car weights above a 1 s running level, a landing from 2) were a guess and did not survive the drive below.

**Live check (ticket 15, box 4).** What to look for in the telemetry:
- On a straight at constant speed, `load0-3` each sit near `mass × 9.8 / 4`. Front and rear differ by the weight split, and they grow a little with speed from aero downforce.
- `mass` is constant and non-zero.
- The loads go to 0 on wheels whose `ground` is 0.
- Over a kerb, the front pair jumps, then the rear pair. On a landing, all four spike well above their resting level.
- `bump` fires on kerbs and `landing` on the landing, but neither fires on smooth road.

### Wheel loads, live (drive of 2026-10-18)

380 s, about 60 ticks/s, a 1.1-mass car, surfaces 1 and 16 only (plain road; no kerb id). Replayed offline through a copy of the detector (a script outside the repo; the CSV is not committed).

- **The field is right.** At rest the four raw loads sum to `mass × 9.8` (3.40 + 3.41 + 2.02 + 2.02 = 10.86 against 10.78). With downforce the sum grows to about 1.7-1.9 car weights at 20-60 m/s. A wheel with `ground` 0 carries 0, but the `ground` byte lags: over crests all four loads read 0 for a few ticks while `ground` stays 1.
- **Road texture.** At speed the sum ripples every tick and jumps from ~1.8 to 2.6-4.4 every quarter second, about 1.2-1.6× the running level. The first detector (a bump at 0.2 car weights over the level) fired 364 bumps on steady road (speed > 5 m/s, no impact near), 63.6 a minute, median gap 0.33 s, median strength 0.08: the constant light ticking the user felt.
- **Landings without air.** 13 of its 14 landings had no two wheels off the ground in the 30 ticks before. 12 are a single tick of 11-26 car weights with all four wheels down and the sum back near the level on the next tick (compressions over dips); two are a sustained 4 car weights at ~37 m/s.
- **The real jump** (t ≈ 169.8 s): off a crash on two wheels, 36 ticks with all four in the air, one wheel touches and carries ~1 car weight down a slope, then two wheels slam down from ~0.05 to 2.3 car weights (t ≈ 171.5 s). The first detector played that as a 0.45 bump, because its 1 s level was still up from the crash, and then a full landing 0.95 s later on a one-tick dip spike.

**The detector now** (`RumbleDetectors.h`, host tests in `RumbleSurfaceTests.cpp`):
- A bump is a rise that doubles the running level (relative, so downforce doesn't lower the bar; the level is floored at 0.5 car weights so a car in the air doesn't bump on the first touch), full strength at 4× the level.
- A landing needs the car in the air first: two or more wheels off the ground (`ground` bytes, not zero loads, which the road ripples produce at every seam) within 0.3 s before, and a rise of 1.5 car weights over the least load it had there. Strength is the larger of rise ÷ 4 car weights and time in the air ÷ 1 s. One spell in the air lands once; the next starts when three wheels are back down.
- Without air every spike is at most a bump, the 14-car-weight ones a full-strength bump.

| Replay of the drive | First detector | Now |
|---|---|---|
| Bumps on steady road (surfaces 1/16) | 364, 63.6/min, median gap 0.33 s | 31, 5.4/min, median gap 5.6 s (16 of them the one-tick ≥ 8 car-weight dips, 15 below strength 0.5) |
| Landings with two wheels up in the 30 ticks before | 1 | 4 (the jump at full strength; three crest hops of 0.1-0.25 s at 0.38-0.47, below the heavy-motor gate) |
| Landings without | 13 | 0 |
| The jump at t ≈ 171.5 s | a 0.45 bump | a landing, strength 1 |

Still open: no kerb in this drive, so the bump threshold is not checked against a real kerb strike.

Still to fill in from a drive that notes what was under the car: the surface ids seen on each known surface.

| Surface | Ids seen (`surface0`, `surface1`) |
|---|---|
| Tarmac | |
| Kerb / rumble strip | |
| Grass | |
| Dirt / gravel | |
| Metal grate / bridge | |

## 5. Tyres: pedals, contact, slip and skid (ticket 10)

Static only (Ghidra `D:\GhidraProjects\NFSU2`, `/speed2.exe`, read-only session), against troikoss's `Drivetrain.h`, `VehicleMover.h`, `PhysicsMoverUpdate.cpp` and `WheelPreparation.cpp` at `1087484`. Every row is **unconfirmed (static)** until the telemetry drive below.

**The car's +0x40 block is the mover's `DrivetrainAuxiliary`** (`state58`). The mover export `0x5A5540` writes it each physics step, and its offsets line up with the fields above: aux+0x30 velocity = car+0x70, aux+0x3EC signed forward speed (velocity · heading) = car+0x42C, aux+0x3F4 gear (drivetrain+0x3C) = car+0x434, aux+0x400 display RPM = car+0x440, aux+0x354 surfaces = car+0x394. So the reader can take the per-wheel copies from the car without walking `car->mover34->wheels38[i]`.

### Brake and handbrake: not swapped

`VehicleMover::DistributeBrakes` `0x5A4D80` settles it:

- input **+0x214 is the brake**: every wheel gets `wheel+0x178 = 2 × bias × input[0x214]`, with the brake bias `record+0x27C` (front wheels take `1 - bias`); the launch hold swaps in a fixed rear brake when throttle and brake are both down at low speed.
- input **+0x210 is the handbrake**: `wheel+0x17C = moverHandbrakeTable[i] × input[0x210]`, and the table at `0x7FC074` is `{0, 0, 1, 1}`, so it acts on the rear wheels only; the grip ramp `mover+0x70` also falls while `input[0x210] >= 0.5`.
- This also fixes the wheel order: **0-1 front, 2-3 rear**, as the core assumes.

The setters agree (`0x5EB8F0` writes +0x214, `0x5EB900` +0x210). Status of both rows in section 1 moves from "candidate" to unconfirmed (static).

### Per wheel

`DrivetrainWheel::PrepareForces` `0x5A8280`, per wheel, every physics step:

- `local` = the contact-patch velocity `wheel+0xF0` in the wheel frame `wheel+0x70`: x along the tyre, y across it;
- `wheel+0x118` (copy `+0x16C`) = `radius (spec+0x10) × spin (wheel+0x28) - local.x`: the **longitudinal slip in m/s**, + wheelspin, - braking (a locked wheel has spin 0, so slip = -road speed);
- sliding, i.e. |slip| > 0.5 m/s (`0x7FC704`), or the slip angle over the tyre's limit (`correction spec+0`), or locked (`wheel+0x10C`, set by `UpdateLockState 0x59D400`): `wheel+0x160 = 1`, `wheel+0x100 = slip`; gripping: `wheel+0x160 = 0`, `wheel+0x100 = 0`;
- `wheel+0x104 = local.y`: the **sideways speed in m/s**, always set;
- `wheel+0x11C`: the wheel touches the road (`SetContact 0x59D160`); the skid marks (`UpdateEffects 0x59DBB0`) need it.

The export `0x5A5540` copies them to the car:

| Field | Car | From | Status |
|---|---|---|---|
| On the road ×4 | `car+0x390+i` (byte) | `wheel+0x11C` | unconfirmed (static). Bytes 0-1 are section 1's "surface flags": the FF's effect 9 runs while both **front** wheels are off the road |
| Slip ×4 | `car+0x3B4+8i` (float, m/s) | `wheel+0x100`: signed slip while sliding, 0 while gripping | unconfirmed (static) |
| Skid ×4 | `car+0x3B8+8i` (float, m/s) | `wheel+0x104`: sideways speed | unconfirmed (static) |
| Wheels on the road | `car+0x424` (int) | +1/-1 on each contact edge | not read |
| Slip display | `car+0x41C`, `car+0x420` | max \|slip\| of wheels 0/3 and 1/2, over 6 m/s (`0x7A1A24`), clamped to 1 | not read |

When `mover+0x84` is set the export writes 0 for both slip and skid. Which cars or modes set it is not known (it also cuts grip on undriven wheels at full throttle in `0x5A4D80`); watch for all-zero slip in telemetry.

### What the snapshot makes of them

`RumbleMapTyres` (`RumbleGame.h`): `onGround[i] = car+0x390+i != 0`; `slip[i]` and `skid[i]` copied, 0 on a wheel off the road (the game lays no skid mark there either); the slip is negated while the signed speed is below -1 m/s, because the game measures it along the heading, so reversing would read wheelspin as braking. The core's MW tyre mixing (`MixTyres`) then plays lockup (brake or handbrake > 0.3, slip below -3 m/s), wheelspin (throttle > 0.3, slip above 3 m/s) and slide (sideways speed above 2 m/s, front wheels × 0.25), all in the Tyres category.

Expected tuning risk: the skid is the contact patch's sideways speed, not a slide flag, so a hard grip corner at high speed already has a few m/s of it at the rear. If telemetry shows the slide texture running in clean corners, gate it on `wheel+0x160` or raise `RUMBLE_SLIDE_MIN_SKID`.

### Telemetry

Twelve columns at the end of each line: `ground0-3, slip0-3, skid0-3` (raw, before the reverse flip). Live checks for the test drive: a launch (rear slip > 3 on a RWD car, front on FWD), a panic stop (slip near -speed on locked wheels, `brake` 1, `handBrake` 0), a handbrake turn (`handBrake` 1, rear slip negative, rear skid large), a drift (rear |skid| several m/s), a jump (ground 0 in the air) and reversing (signs).

## 6. Surface ids (ticket 07, static)

The game's surface table is at `0x800F78`: 0x98-byte records, a name pointer, 0, then the id. Ids: 1 ROAD, 2 ROAD_WET, 3 ROAD_DRIFT, 4-6 ROAD_SMOKE_1-3, 7 ROAD_BRIDGE, 8 DIRT, 9 GRAVEL, 10 ROUGH_ROAD, 11 COBBLESTONE, 12 STAIRS, 13 PUDDLE, 14 DEEP_WATER, 15 GRASS, 16 SIDEWALK, 17 WOOD, 18 PLASTIC, 19 GLASS, 20 SOLID_WALL, 21 SEE_THROUGH_WALL, 22 PLANT, 23 POST, 24 PILLAR, 25 METAL_GRATE, 26 METAL, 27 CHAINLINK, 28 CAR.

Evidence that car+0x394/+0x398 hold these ids: the FF code `0x406460` gives `SetSurface` levels to 8 (80), 9 (80), 10 (90), 11 (100), 15 (40, kind 2), 16 (100) and 17 (140), i.e. dirt, gravel, rough road, cobbles, grass, sidewalk and wood, and nothing to the road ids. Its "id 13 above 23 m/s" rumble is therefore a **puddle splash**, not a kerb. The GC build's terrain 25 is METAL_GRATE, as here. There is no kerb surface; ROUGH_ROAD is taken as rumble strips. SIDEWALK (16) was first taken as the pavement kerb, but in the first live drive it came and went mid-road, so it is plain road now and nothing marks a pavement kerb (§4). The id→class table is `src/inc/RumbleSurfaces.h`; every row is **unconfirmed** until the live drive fills §4. Also unconfirmed: front/rear vs left/right, and that 0 means no contact. The snapshot does not infer contact from the id: `onGround` comes from the ground bytes `car+0x390+i` (§5); an id of 0 only means no surface class (no texture, no kerb knock).
