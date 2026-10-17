# UG2 car snapshot: fields, offsets and status

Date: 2026-10-17. Ticket: `.scratch/ug2-rumble/issues/04-live-car-snapshot-telemetry.md`. Target: NFSU2 PC v1.2 US `speed2.exe` (SHA-256 in `docs/tooling.md`).

**Credit.** The offsets, globals and function names come from [troikoss/nfsu2-re](https://github.com/troikoss/nfsu2-re/tree/1087484d3a96cfa9a2a9e3aeea614b878941e053) at `1087484` (MIT), mainly `OriginalSymbols.ld`, `VehicleMover.h`, `HumanSteeringFeedback.cpp` and `PauseMenu.h`. This note adds the static checks in Ghidra (`D:\GhidraProjects\NFSU2`, `/speed2.exe`), the gear encoding, the live-RPM choice, the pedal setters and the frame counter.

**Status.** Every field is **unconfirmed (static)**: it was read off the code in Ghidra, not watched in a running game. The live test drive in the ticket's comments turns each row into **confirmed** or **wrong**. Code: `src/NFSU2_Rumble/CarReader.cpp` (the reads), `src/inc/RumbleGame.h` (what they mean).

## 1. Car fields

`car = *(void**)HumanSteering` at the entry of `0x406460`. The reader takes it only when `car+0x28 == 1` (human) and `car+0x18 != 0` (race entry), the first two checks the function makes itself.

| Field | Location | Static evidence | Status |
|---|---|---|---|
| Driver type | `car+0x24` (int) | `Car_SetDriverType5EBA30` stores it (`pc-tick-hook.md` 3.3). Logged to tell type 1 from the type-2 double tick | unconfirmed (static) |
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
| Wheel loads ×4 | `car+0x370..+0x37C` (floats) | `0x406460` sums them and jolts above `_clutchReleasedThreshold` (0.05) | unconfirmed (static); which wheel is which is unknown |
| Surface flags | `car+0x390`, `car+0x391` (bytes) | `0x406460` starts FF effect 9 when both are 0 and stops it when either is set. Meaning unknown | unconfirmed (static) |
| Surface ids | `car+0x394`, `car+0x398` (int) | `0x406460` maps ids 8-11 and 15-17 to `SetSurface` levels, and rumbles on id **13** above `_forceFeedbackRumbleSpeed` (23 m/s) | unconfirmed (static); meanings and front/rear vs left/right unknown |

Not in the snapshot yet (later tickets): NOS state, per-wheel slip and skid, wheels on the ground. The core snapshot leaves them at zero, and its `surface[]` at -1 until ticket 07 maps the UG2 ids into a surface table.

## 2. Game state and frame

| Value | Location | Use |
|---|---|---|
| GameFlowManager state | `*(int*)0x8654A4` | `!= 6` → menus (`pc-tick-hook.md` 4) |
| In-game flow | `**(int**)0x8900D8` | null or `!= 4` → paused |
| Replay | `**(int**)0x8650B8` | `!= 0` → replay (candidate) |
| Race stage | `**(int**)0x890118` | 1-3 → countdown; anything else, or a null pointer → driving |
| Frame counter | `*(unsigned*)0x7FB724` (`collisionFrame7FB724`) | `0x57a0e0`, called only from `MainLoop5811C0`, does `++` on it once per pass (next to the `hudClock86518C` update). The two calls of a type-2 car in one world step see the same value, so the frame gate samples the first one |

Order: menus, then paused, then replay, then countdown, else driving (`RumbleClassifyGameState`). Every row is **unconfirmed (static)**, in particular the replay flag and the race stage in free roam.

## 3. Telemetry log

`Telemetry = 1` writes `<asi name>_telemetry.csv` next to the ASI: a header, then one line per sampled tick, flushed at least every 0.5 s and on DLL detach. Columns: `time` (QPC s), `frame`, `device`, `state`, the raw globals `flow, gameFlow, replay, raceStage` (`-` for a null pointer), then `driverType, speed, speed42C, vx, vy, vz, gear` (raw), `pendingShift, rpm, gas, brake, handBrake, load0-3, surface0, surface1, surfaceFlag0, surfaceFlag1`. When a car pointer is bad, the car columns are empty and `NFSU2_Rumble.log` gets one `snapshot skipped` line.

## 4. Live results

None yet. Fill in from the test drive (ticket 04 comments): per field confirmed / wrong, and the surface ids seen on each known surface.

| Surface | Ids seen (`surface0`, `surface1`) |
|---|---|
| Tarmac | |
| Kerb / rumble strip | |
| Grass | |
| Dirt / gravel | |
| Metal grate / bridge | |

## 5. Surface ids (ticket 07, static)

The game's surface table is at `0x800F78`: 0x98-byte records, a name pointer, 0, then the id. Ids: 1 ROAD, 2 ROAD_WET, 3 ROAD_DRIFT, 4-6 ROAD_SMOKE_1-3, 7 ROAD_BRIDGE, 8 DIRT, 9 GRAVEL, 10 ROUGH_ROAD, 11 COBBLESTONE, 12 STAIRS, 13 PUDDLE, 14 DEEP_WATER, 15 GRASS, 16 SIDEWALK, 17 WOOD, 18 PLASTIC, 19 GLASS, 20 SOLID_WALL, 21 SEE_THROUGH_WALL, 22 PLANT, 23 POST, 24 PILLAR, 25 METAL_GRATE, 26 METAL, 27 CHAINLINK, 28 CAR.

Evidence that car+0x394/+0x398 hold these ids: the FF code `0x406460` gives `SetSurface` levels to 8 (80), 9 (80), 10 (90), 11 (100), 15 (40, kind 2), 16 (100) and 17 (140), i.e. dirt, gravel, rough road, cobbles, grass, sidewalk and wood, and nothing to the road ids. Its "id 13 above 23 m/s" rumble is therefore a **puddle splash**, not a kerb. The GC build's terrain 25 is METAL_GRATE, as here. There is no kerb surface; ROUGH_ROAD is taken as rumble strips and SIDEWALK as the pavement kerb. The id→class table is `src/inc/RumbleSurfaces.h`; every row is **unconfirmed** until the live drive fills §4. Also unconfirmed: front/rear vs left/right, and that 0 means no contact.
