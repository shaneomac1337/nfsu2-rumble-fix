# GameCube UG2 rumble system (reference for ADR 0002)

Date: 2026-10-17. Target: GameCube USA `GUGE69`, `Speed.elf` (unstripped, 22,210 symbols), analysed in Ghidra 12.1.4 with GameCubeLoader (Gekko/Broadway). All addresses are GC virtual addresses. Everything below comes from static analysis; nothing was observed live in Dolphin.

**Status of each claim.** "GC: read from code" means the decompile and disassembly show it directly. "Inferred" means a reasonable reading that was not checked live. Every PC mapping in §7 is **unconfirmed**: nothing has been watched on the PC exe yet (that is tickets 01/04).

---

## 1. Ghidra setup: small-data bases

PowerPC EABI code reaches `.sdata`/`.sbss` through `r13` and `.sdata2`/`.sbss2` through `r2`. The ELF carries the linker symbols:

| Register | Value | Symbol |
|---|---|---|
| `r13` | `0x80474DE0` | `_SDA_BASE_` (= `.sdata` start `0x8046CDE0` + `0x8000`) |
| `r2` | `0x80484DE0` | `_SDA2_BASE_` |

They were set as context-register values over `.init`+`.text` (`0x80003100`–`0x80315207`), using `ProgramContext.setValue` in a transaction. After that, `bRumbleEnabled`, `RumbleStartRange`, `pCurrentRace` and the other small globals decompile by name.

**Caveat:** the shared project `D:\GhidraProjects\NFSU2_GC` was locked by another Ghidra MCP process for the whole session (`LockException`, even read-only). The values were therefore set and saved in a copy of the project, `GC02` in this session's scratchpad (`...\scratchpad\ghidra2\GC02.gpr`). The shared project still needs the same two values set (see the ticket comment). Note that Ghidra's stored references to r13 globals predate the context and are missing: xrefs to `bRumbleEnabled` and similar return only the symbol entry. Re-running auto-analysis would add them. This doc found r13 users by scanning for `-0xNNNN(r13)` operands.

## 2. Architecture

```
game code ──TriggerPortRumble(type, port, input)──► PortRumble(&RumbleSettings[type], port, input)
                                                      │ gates (§5), maps input → scale
                                                      ▼
                                       tRumbler::StartRumble(env, scale, priority)   (PortRumblers[port])
MainLoop ─► UpdatePortRumblers() each frame:
              tRumbler::Update(RealTimeElapsed) → level 0..255
              level changed → SetRumble(port, level, level) → RawRumbleValues[port]
              UpdateRumbleShutoffTime(RealTimeElapsed)          (fatigue lockout, §5.3)
PrepareToGetJoystickData() ─► level > RumbleStartRange(60) ? PAD_MOTOR_RUMBLE : STOP / STOP_HARD
                              ─► PADControlAllMotors()
```

| Function | Address |
|---|---|
| `tEnvelope::OutOfRange(float)` | `0x8019CF70` |
| `tEnvelope::GetValue(float)` | `0x8019CFFC` |
| `tRumbler::GetEnvelopeValue(int)` | `0x8019D080` |
| `tRumbler::StartRumble(tEnvelope*, float, signed char)` | `0x8019D0D4` |
| `tRumbler::Update(float)` | `0x8019D238` |
| `UpdateRumbleShutoffTime(float)` | `0x8019D34C` |
| `UpdatePortRumblers()` | `0x8019D498`, called from `MainLoop` (`0x8019407C`, call at `0x801942A8`) |
| `CancelRumbling(JoystickPort)` | `0x8019D564` |
| `PortRumble(sRumbleSettings*, int, float)` | `0x8019D5AC` |
| `TriggerPortRumble(eRumbleType, int, float)` | `0x8019D6D8` |
| `CanRumble(unsigned char)` | `0x801EB0F0`: always returns 1 |
| `SetRumble(int, unsigned char, unsigned char)` | `0x801EB0F8` |
| `PrepareToGetJoystickData()` | `0x801EAE9C` (reads the start and stop ranges at `0x801EAFA0`/`0x801EAFB8`) |
| `Car::MaybeRumble()` | `0x80222BF4`, called from `World::DoTimestep` (`0x80210BE0`, call at `0x80211018`) |
| Static init of all tables | `__static_initialization_and_destruction_0` `0x801A6E94` (writes at about `0x801A7260`) |

### 2.1 Data layouts (GC: read from code)

`tRumbler`, 0x30 bytes, with three envelope slots:

| Offset | Field |
|---|---|
| +0x00 | `tEnvelope* env[3]` (null = free slot) |
| +0x0C | `float t[3]`: envelope time |
| +0x18 | `float scale[3]` |
| +0x24 | `signed char priority[3]` (0xFF/-1 when freed) |
| +0x28 | `int level` (0..255, this frame) |
| +0x2C | `int prevLevel` |

`PortRumblers` (`0x803DCCA0`) is `tRumbler[2 ports][2]`, 0x60 per port. `PortRumble` only ever starts the first rumbler of a port, so the second is updated but never used.

`tEnvelope`, 8 bytes, is `{ float (*points)[2]; int count; }`: (time, level) pairs, linearly interpolated, with value 0 outside `[t0, tLast)`.

`sRumbleSettings`, 0x10 bytes, 12 entries at `RumbleSettings` `0x803DCB80` (in `.bss`, filled by the static init):

| Offset | Field |
|---|---|
| +0x0 | `int type` (row index into `RumbleShutoffTime` and `RumbleTriggerTimer`) |
| +0x4 | `signed char priority` |
| +0x5 | `char enabled` |
| +0x8 | `tEnvelope* envelope` |
| +0xC | `float* coeffs`: `{inMin, inMax, scaleMin, scaleMax[, levelMin, levelMax]}` |

### 2.2 How one rumble plays (GC: read from code)

- **Input to scale.** `PortRumble` ignores the call if `input < inMin`, clamps `input` to `inMax`, then `scale = lerp(scaleMin, scaleMax, (input-inMin)/(inMax-inMin))`.
- **Scale stretches the envelope in time and in level.** Each frame `t += RealTimeElapsed / scale` and `level = (int)(scale * env(t))`. A scale of 2 therefore plays the envelope twice as long and twice as loud. The rumbler's level is the **max over its three slots**, clamped to 0..255.
- **Slot choice** (`StartRumble`):
  - Slots whose priority is above the new rumble's priority are never touched.
  - The first free slot is taken.
  - Otherwise the weakest occupied slot (lowest priority, ties broken by lowest current level) is replaced if its priority is lower than the new one's, or its scale is smaller.
  - `t` restarts at 0.
- **Motor.** `UpdatePortRumblers` calls `SetRumble(port, level, level)` only when the level changed this frame. `PrepareToGetJoystickData` then turns the 0..255 level into the GC's on/off motor:
  - above `RumbleStartRange` (60): `PAD_MOTOR_RUMBLE`;
  - above `RumbleStopRange` (30): `PAD_MOTOR_STOP`;
  - otherwise: `PAD_MOTOR_STOP_HARD`.
  - The command array is zeroed every call, so a port whose level did not change that frame is also sent STOP (inferred side effect).

  **On the GC pad, "rumble" means level > 60/255.**

## 3. Rumble types

The names come from `RumbleDebugNames` (`0x8035F774`). Settings and coefficient arrays were read from the static init and from `.rodata`.

| # | Name | Prio | Enabled | Envelope | Input range → scale | Extra |
|---|---|---|---|---|---|---|
| 0 | Impact | 8 | 1 | Small | 2 .. 11 → 0.3 .. 2.0 | `fImpactIntensityCoeffs` `0x8033157C` |
| 1 | Road Noise | 6 | 1 | RoadNoise0/1 | 0.001 .. 0.025 → 1.1 .. 1.5 | also first-point level 25 .. 85 (`fRoadNoiseIntensityCoeffs` `0x80331554`) |
| 2 | Shock Sway | 5 | 1 | ShockSway | 9 .. 40 → 0.95 .. 1.5 | `0x80331534` |
| 3 | Shock Bottom | 9 | 1 | **Small** | 1 .. 3 → 1.0 .. 2.0 | `0x8033156C` |
| 4 | Single RoadBump | 5 | **0** | SingleRoadBump | 0 .. 1 → 0.3 .. 2.0 | `fRoadBumpIntensityCoeffs` `0x8033158C` |
| 5 | Double RoadBump | 5 | **0** | DoubleRoadBump | 0 .. 1 → 0.3 .. 2.0 | same |
| 6 | Engine Heat | 5 | 1 | EngineHeat | 0 .. 1 → 1.5 .. 3.0 | `0x803315C4` |
| 7 | Gear Grind | 7 | 1 | GearGrind | 0 .. 1 → 0.3 .. 3.0 | `0x803315B4` |
| 8 | NOS | 10 | 1 | NOS | 0 .. 1 → 1.0 .. 1.9 | `0x803315E4` |
| 9 | EngineRev | 7 | 1 | EngineRev | 0.3 .. 0.9 → 1.2 .. 2.75 | `0x803315D4` |
| 10 | Drift | 6 | 1 | Drift | 5 .. 15 → 2.0 .. 2.5 | `0x80331544` |
| 11 | Burnout | 6 | 1 | Burnout | 1 .. 10 → 1.15 .. 1.9 | `0x803315F4` |

- Road bumps (4, 5) are compiled in and triggered, but switched off in the settings, so the shipped GC game never plays them.
- `BigRumbleEnvelope` and `BinaryRumbleEnvelope` are built but no setting uses them.
- Impact and Shock Bottom share the Small envelope.
- **Road Noise** is special: `TriggerPortRumble` picks `RoadNoiseRumbleEnvelope1` for port ≠ 0 and `...0` for port 0. Before playing it, it rewrites that envelope's first-point level to `lerp(25, 85, inputFraction)`, so road noise also gets louder at its start, not only through the scale.

### 3.1 Envelopes (points, in seconds at scale 1 and level 0..255)

| Envelope | Points (t s, level) | Shape |
|---|---|---|
| Small (`0x8035F614`) | (0, 255) (0.05, 200) (0.07, 80) (0.8, 0) | hard hit, fast drop to 80 by 70 ms, long tail to 0 at 0.8 s |
| Big (`0x8035F634`, unused) | (0, 255) (0.15, 255) (0.2, 120) (1.2, 0) | 150 ms full hold, then a 1 s tail |
| ShockSway (`0x8035F654`) | (0, 70) (0.05, 15) (0.1, 0) | soft 100 ms blip |
| RoadNoise0/1 (`0x8035F66C`/`0x8035F684`) | (0, **25..85**) (0.05, 15) (0.1, 0) | 100 ms blip, start level set per call |
| Binary (`0x8035F69C`, unused) | (0, 255) (0.15, 255) | 150 ms square |
| SingleRoadBump (`0x8035F6AC`) | (0, 140) (0.07, 0) | 70 ms ramp-down |
| DoubleRoadBump (`0x8035F6BC`) | (0, 255) (0.05, 0) (0.07, 255) (0.15, 0) | two hits 70 ms apart (front then rear axle) |
| GearGrind (`0x8035F704`) | (0, 255) (0.075, 20) (0.2, 0) | sharp 75 ms knock with a 0.2 s tail |
| EngineHeat (`0x8035F71C`) | (0, 45) (0.25, 35) | low 250 ms plateau, re-armed each step |
| EngineRev (`0x8035F72C`) | (0, 45) (0.01, 1) | 10 ms tick, re-armed each step |
| NOS (`0x8035F73C`) | (0, 70) (1.0, 1) | 1 s linear fade |
| Drift (`0x8035F74C`) | (0, 45) (0.01, 0) | 10 ms tick, re-armed each step |
| Burnout (`0x8035F75C`) | (0, 55) (0.01, 15) (0.05, 0) | 50 ms tick, re-armed each step |
| ShakeAmplitude (`0x8035F6DC`) | (0, 1) (0.1, 0.7) (0.3, 0.5) (0.5, 0.4) (1.0, 0) | camera shake, not rumble |

### 3.2 What each pulse actually does on the pad

Simulated at 60 fps with the code's rules (`t += dt/scale`, `level = scale·env`, motor on if level > 60). "On" is how long the GC motor actually runs.

| Type | At min scale: length / peak / on | At max scale: length / peak / on |
|---|---|---|
| Impact (Small) | 0.25 s / 76 / ~1 frame | 1.6 s / 255 / 1.05 s |
| Shock Bottom (Small) | 0.8 s / 255 / 0.25 s | 1.6 s / 255 / 1.05 s |
| Road Noise (level 85) | 0.12 s / 93 / 2 frames | 0.15 s / 127 / 3 frames |
| Road Noise (level 25) | 0.12 s / 27 / off | 0.15 s / 37 / off |
| Shock Sway | 0.10 s / 66 / 1 frame | 0.15 s / 105 / 3 frames |
| Single RoadBump* | 0.03 s / 42 / off | 0.15 s / 255 / 0.12 s |
| Double RoadBump* | 0.05 s / 76 / 1 frame | 0.30 s / 255 / 0.27 s (two bursts) |
| Engine Heat | 0.38 s / 67 / 0.17 s | 0.75 s / 135 / 0.75 s |
| Gear Grind (input always 1.0 → scale 3.0) | n/a | 0.6 s / 255 / 0.23 s |
| NOS (input always 1.0 → scale 1.9) | n/a | 1.9 s / 133 / 1.05 s |
| EngineRev | 1 frame / 54 / off | 2 frames / 123 / 1 frame |
| Drift | 2 frames / 90 / 1 frame | 2 frames / 112 / 1 frame |
| Burnout | 0.07 s / 63 / 1 frame | 0.10 s / 104 / 1 frame |

\* disabled in shipped settings.

The textures (Road Noise, Shock Sway, Engine Heat, EngineRev, Drift, Burnout) are re-triggered on every world timestep while their condition holds. Their short envelopes therefore chain into a continuous, input-modulated buzz, and the slot rules (§2.2) decide which instance is the loudest. One-shot pulses are Impact, Gear Grind (continuous while grinding, though) and NOS.

## 4. Call sites

All calls are gated by `Player::GetVibration(player)` (`0x803BC2C0 + player->index*0x40`, the per-player "Rumble Feature" option). Port = `player+8`.

### 4.1 `Collision::AddImpulse(bVector3* pos, bVector3* impulse, float)`: `0x801AB990` (call at `0x801ABE5C`)

- **Impact (0).** For each of the up to two colliding `Car`s that has a player (`car+0x18`), and when `pRaceCoordinator` is non-null and its state ≠ 5 (INSTANT_REPLAY):
  - `input = |impulse| · massFactor`, with `massFactor = min(1, 1.3 / *(car+0x20)+0x110)` (inferred: mass in tonnes, so heavy cars are damped);
  - the input is ×10 when `GetCollisionBodyType(…) == 1` (inferred: the other body is static world geometry or a wall, not a car);
  - inputs below 2 are ignored, and the pulse is full from 11 up.

### 4.2 `Car::MaybeRumble()`: `0x80222BF4`, each world timestep per car

Called from `World::DoTimestep` for every car in the player-car list when `*pRaceCoordinator != 5` (not instant replay). It returns early if `car+0x18` (player) is null, or if the car is a `RacingCar` that `IsFinishedRacing`.

The GC `Car` holds a `CarState` at `+0x40`. Offsets below are on `Car`.

| Type | Condition | Input (strength) |
|---|---|---|
| 2 Shock Sway | all 4 wheels on ground (`car+0x434 == 4`, the CarState wheels-on-ground count) | `‖(car+0x118, car+0x11C)‖ + |car+0x80|`. `+0x80` is the vertical (z) linear acceleration (Δvel z/dt, from `Car::FinishMovement` `0x8021FB80`); `+0x118/+0x11C` is the Δ/dt of the angular velocity x,y (inferred: roll/pitch acceleration). Range 9..40. |
| 10 Drift | 4 wheels down | `|CarState::GetYaw()| · speed` (`car+0x440` = `‖velocity‖` m/s). `GetYaw` is the slip angle, 0 below a minimum speed. Range 5..15. |
| 11 Burnout | 4 wheels down **and** `car+0x47C != 0` (burnout counter set by `PhysicsMover::CalcBurnout`) | `0.25 · Σ_wheels ‖(car+0x3AC+8i, car+0x3B0+8i)‖` (per-wheel slip vector from the tyre model). Range 1..10. |
| 1 Road Noise | always | `Σ car+0x358[4] · Graph(gRoadNoiseSpeedScale, speed)`. `car+0x358[i]` is the per-wheel road-noise value from the tyre (`wheel+0x164`), 0 when the wheel is airborne. The speed graph goes 0 at 1.39 m/s (5 km/h) to 1 at 13.9 m/s (50 km/h). Range 0.001..0.025. |
| 3 Shock Bottom | always | `0.25 · Σ car+0x368[4]` (inferred: per-wheel suspension bottom-out / compression overshoot). Range 1..3. |
| 4 Single RoadBump (disabled) | a wheel newly enters terrain **25 = `METAL_GRATE`** (bitmask in `car+0x9B4`, from the per-wheel max terrain `car+0x39C[4]`), and 5 < speed ≤ 13 m/s | 1.0 |
| 5 Double RoadBump (disabled) | as above with speed > 13 m/s and a front wheel's bit changed | 1.0 |
| 7 Gear Grind | `Car::IsGrindingGears()` (human car, the drivetrain grind value is above a threshold) | 1.0 (scale 3.0) |
| 6 Engine Heat | not grinding, and `GetEngineHeat() > EngineHeatPenaltyThreshold (0.6)` | `(heat − 0.6) / 0.4`, i.e. 0..1 as heat goes 0.6..1.0 |
| 9 EngineRev | race stage `*pCurrentRace == 3` (countdown / start line, see §5.2) | `rpm / redline`: `car+0x450` (or the `TestRPM` debug override when it isn't 100) over `*(car+0x20)+0x1F8`. Range 0.3..0.9. |

(The block at `car+0x95D`/`+0x388`/`+0x95C` computes a wheel index that is never used.)

### 4.3 `Player::RacingJoyHandler(...)`: `0x8021A930` (call at `0x8021B070`)

- **NOS (8).** On the NOS button-down event (`JoyEvent 0xA3/0xA4`), when `IsNitrousAvailable` and `CarState::StartNitrous` succeeds: `TriggerPortRumble(NOS, 1.0, port)`. This is one 1.9 s fading pulse per engage, motor on for about 1 s. There is no sustain while NOS burns.

### 4.4 `SetRumble` and `CancelRumbling`

- `SetRumble` is called only from `UpdatePortRumblers` (the level changed) and from `CancelRumbling`.
- `CancelRumbling` is called only from `TypeChangedHandler` `0x8019BC5C`, i.e. when the controller type in a port changes (unplugged or swapped).
- `PADControlAllMotors` is also called by `DVDErrorTask` (a disc error stops the motors).

## 5. Gating and stopping

### 5.1 Switches

| Switch | Where | Effect |
|---|---|---|
| `bRumbleEnabled` | `0x8046E040` (`.sdata`), initial value 1 | checked in `PortRumble`. No code writes it, so it is a build-time or debug switch. |
| `sRumbleSettings.enabled` | per type | turns off road bumps (4, 5) |
| `Player::GetVibration` | per-player option table | the user's "Rumble Feature" toggle, checked at every call site |
| `CanRumble(type)` | `0x801EB0F0` | stub, always returns 1 |

### 5.2 Game-state gate (in `PortRumble`)

```
if ((GameFlowState != RACING || rc == RACE_IN_PROGRESS || rc == PAUSE)
    && bRumbleEnabled && settings->enabled
    && input >= inMin && RumbleShutoffTime[type][port] >= 0)
    if (GameFlowState != IN_FRONTEND) StartRumble(...)
```

- `GameFlowState` is `TheGameFlowManager+0x24` (`0x803DBB48`). Enum order from the string table: 0 NONE, 1 LOADING_FRONTEND, 2 UNLOADING_FRONTEND, **3 IN_FRONTEND**, 4 LOADING_REGION, 5 LOADING_TRACK, **6 RACING**, 7 UNLOADING_TRACK, 8 UNLOADING_REGION, 9 EXIT_DEMO_DISC. `MainLoop` only steps the world in state 6, which matches.
- `rc = *pRaceCoordinator`. RCState order from its string table: 0 NONE, 1 LOADING, 2 CAMERA_FLYBY, 3 PRERACE, **4 RACE_IN_PROGRESS**, **5 INSTANT_REPLAY**, **6 PAUSE**, 7 POSTRACE, 8 TUTORIAL.
- The race stage `*pCurrentRace` (`eRaceStage`): `RCStatePreRaceCallback` sets stage 3 at the same moment it moves the RC to RACE_IN_PROGRESS (countdown start), and stage 4 is the racing stage that drag, burnout and airtime code checks. EngineRev therefore fires only during the **start-line countdown**, which the RC already counts as RACE_IN_PROGRESS.

What this means in practice:

- **Front end:** never (state 3).
- **Loading, fly-by, pre-race intro, post-race, tutorial:** blocked by the RC check.
- **Instant replay:** `MaybeRumble` and `AddImpulse` skip it (rc 5), and `MainLoop` doesn't step the world while `ReplayManager+0x1C` is set (playback).
- **Pause:** `IsPaused()` stops the world timestep, so no new triggers come in, but `UpdatePortRumblers` keeps running on real time. Pulses already playing finish (up to about 1.9 s for NOS) and are **not** cancelled. The PAUSE RC state is explicitly allowed.
- **Countdown:** only EngineRev (and Road Noise/Shock while stationary, which the speed scale and thresholds make near-zero) can fire.
- **Free roam:** not verified. It presumably runs as RACE_IN_PROGRESS.

### 5.3 Fatigue lockout: `RumbleShutoffTime` and `RumbleTriggerTimer`

These are per type × port tables: `RumbleShutoffTime` is `float[12][2]` at `0x803DCEC4`, and `RumbleTriggerTimer` is `int[12][2]` at `0x803DCC40` (`RealTimer` ticks, 4000/s). `PortRumble` stamps `RumbleTriggerTimer` with `RealTimer` on every successful start. `UpdateRumbleShutoffTime(dt)` runs each frame:

- **Shutoff < 0** (locked out): count back up towards 0 by `dt`, and clear the trigger stamp.
- **Shutoff ≥ 0 and the type was re-triggered within the last 0.25 s:** `shutoff += dt`. Once it reaches **10 s**, set it to **−4 s**.
- **Otherwise:** `shutoff -= dt`, floored at 0.

So any one rumble type that keeps firing continuously for 10 s is muted for 4 s, then allowed again, and the build-up drains at the same rate when it stops. This is the GC's version of the fatigue fade.

### 5.4 Start and stop ranges

`RumbleStartRange = 60` (`0x8046EA6C`) and `RumbleStopRange = 30` (`0x8046EA70`) map the 0..255 level onto the GC motor commands (§2.2). They are not a hysteresis: anything at or below 60 stops the motor (soft above 30, hard at 30 or below).

## 6. GC DWARF and the `Car` layout

- **The DWARF in `Speed.elf` does not cover game code.** The `.debug` section is DWARF v1 (11 MB, 270k DIEs, producer "GNU C++ 2.95.3 SN BUILD v1.72 for Nintendo Gamecube"). It holds only **226 compile units**, all middleware: EA audio (`SNDAEMSI_*`, Csis), VP6/rcmp video, realcore file and thread code, and the Dolphin SDK.
- **It has no `Car`, `CarState`, `tRumbler` or `sRumbleSettings` types.** Ghidra's DWARF importer doesn't read v1 anyway (275 types in the program), so this was checked with a small v1 parser.
- **So the DWARF gives no usable `Car` layout.**

The code does give a partial GC `Car` layout. `CarState` is embedded at `Car+0x40`, and the offsets below are on `Car`:

| GC `Car` offset | Meaning (source) | PC (`speed2.exe`) candidate, research §3.4 |
|---|---|---|
| +0x18 | owning `Player*` | n/a |
| +0x20 | physics/tuning info (`+0x110` mass?, `+0x1F8` redline) | n/a |
| +0x28 | 1 = human/physics car (`IsGrindingGears`, `GetEngineHeat`) | `car+0x28 == 1` human test: **same offset and meaning** |
| +0x68..+0x70 | velocity vector (CarState+0x28, `SetVelocity`) | PC velocity at car+0x70: **differs** |
| +0x78..+0x80 | linear acceleration (Δv/dt) | – |
| +0x358[4] | per-wheel road-noise value | – |
| +0x368[4] | per-wheel shock / bottoming value (inferred) | PC wheel load ×4 at **+0x370** (a near miss) |
| +0x38C[4] / +0x39C[4] | per-wheel terrain this step / max terrain this step | PC surfaces at **+0x394/+0x398** (a near miss, and two ids instead of four) |
| +0x3AC+8i | per-wheel 2D slip | – |
| +0x434 | number of wheels on the ground | PC **gear** at +0x434: **same offset, different field** |
| +0x440 | speed (`‖velocity‖` m/s) | PC speed at +0x42C |
| +0x450 | engine RPM | PC RPM through `*(car+0x968)+0x58` |
| +0x47C | burnout counter | – |
| +0x9B4 | metal-grate wheel bitmask | – |

**Conclusion.** The two builds share the class and many field *names*, and the offsets in the 0x350–0x450 region are close, but the layouts are **not** byte-compatible: there are 4–0x14 byte shifts, and +0x434 holds different things. Use the GC offsets only as a pointer to "the field near here" when searching the PC car, never as a PC offset.

## 7. Mapping to PC signals

All rows are **unconfirmed**: no PC field has been observed live yet (tickets 04 and later). The "evidence" column says why the candidate is plausible.

| GC trigger | GC input | PC candidate signal / car-snapshot field | Evidence | Status |
|---|---|---|---|---|
| 0 Impact (`AddImpulse`) | collision impulse × mass factor (×10 vs static) | speed-drop rule (above 4 m/s drop, 0.15 s gap) on `car+0x42C`; later the contact events `0x5A9430`/`0x5A9570` and audio `0x483E20` arguments (ticket 13) | the PC FFB path uses the same speed-drop rule | unconfirmed |
| 1 Road Noise | per-wheel road noise × speed (5–50 km/h ramp) | surface ids `car+0x394/+0x398` plus speed `car+0x42C` → baseline and surface textures | the PC FFB `SetSurface` uses the same surface ids | unconfirmed |
| 2 Shock Sway | angular xy accel + vertical accel, 4 wheels down | Δ of velocity `car+0x70` (vertical) per tick, or wheel-load spread `car+0x370` | no PC equivalent found yet | unconfirmed |
| 3 Shock Bottom | 0.25 · Σ per-wheel shock (1..3) | wheel-load sum `car+0x370` spikes (PC FFB jolt if Σ > 0.05) → bumps and landings | same role in the PC FFB, adjacent offset | unconfirmed |
| 4/5 Road bumps (off on GC) | wheel entering terrain 25 METAL_GRATE; single below 13 m/s, double above | PC surface id 13 with speed > 23 m/s (the PC FFB rumble case) → **kerb** effect | the PC FFB already has a "rumble on surface X at speed" case; the id meanings differ by build | unconfirmed |
| 6 Engine Heat | drag engine heat > 0.6 | not found on PC | UG2 drag has engine temperature; the field is unknown | unconfirmed |
| 7 Gear Grind | `IsGrindingGears` | gear edge `car+0x434` / `HasPendingShift 0x5ECD70`; the PC `IsGrindingGears 0x5ECE20` (drivetrain `+0x5C > 0`) is the drag HUD's "Missed Shift!" and drives the Miss cue (ticket 12, `drag-shift-timing.md`) | same function and drivetrain offset on both builds | unconfirmed |
| 8 NOS | NOS engage (button + `StartNitrous` succeeds) | NOS-state rising edge: nitrous start tick `car+0x460` set (`nos.md`) | the PC player's button handler `0x602BD0` calls `StartNitrous 0x59FAF0` on the same button-down + available condition | unconfirmed (static) |
| 9 EngineRev | rpm/redline during the countdown (race stage 3) | RPM `*(car+0x968)+0x58` while the PC race stage `**0x890118 == 3` (countdown, `pc-tick-hook.md`) | the race-stage value 3 = countdown matches the GC `SetRaceStage(3)` | unconfirmed |
| 10 Drift | `|slip angle| · speed`, 4 wheels down | `DrivetrainAuxiliary slip3DC/3E0`, `GetSteeringSlip 0x59FA10` × speed → slide | – | unconfirmed |
| 11 Burnout | burnout flag + Σ per-wheel slip | per-wheel slip and skid, throttle at a low speed → wheelspin | – | unconfirmed |
| Gate: RACING ∧ RC ∈ {RACE_IN_PROGRESS, PAUSE}, no FE | `GameFlowManager+0x24`, `*pRaceCoordinator` | PC `*0x8654A4 == 6` (same GAMEFLOW enum: 3 = IN_FRONTEND, 6 = RACING) and `**0x8900D8 == 4` (live, not paused), per `docs/research/pc-tick-hook.md` §4 | the GAMEFLOW enum matches the PC debug names; ticket 01 found this statically | unconfirmed (static on both builds) |
| Gate: replay off | RC 5, `ReplayManager+0x1C` | PC replay candidate `**0x8650B8 != 0`; the PC world-step gate also uses `replay+0x1c` (`pc-tick-hook.md` §3–4) | same `+0x1C` field on both builds | unconfirmed |

## 8. Deviations to expect (for ADR 0002 notes)

None of these are decided here. They are the places where the spec's design differs from the GC, so later tickets can record them as deliberate.

- **The GC motor is on/off at a level of 60/255.** Every strength in §3 matters only as "how long the level stays above 60". Our strengths come from MW.
- **Pause:** GC lets running pulses finish, while the spec stops at once.
- **Countdown:** GC plays only EngineRev, while the spec plays the engine and the road roll. That is close: the road roll fades out at a standstill, and smooth road has none since 2026-10-18.
- **NOS:** GC plays only a 1.9 s fading kick, with no sustain. The spec adds a faint sustain.
- **Gear shift:** the GC has no rumble on a normal shift. It has a gear *grind* only. The spec's gear knock is a MW addition.
- **Kerbs and road bumps:** GC ships them disabled (and tied to metal grates). The spec's kerb effect is a MW addition.
- **Fatigue:** GC hard-mutes a type for 4 s after 10 s of continuous firing. The spec's fatigue fade is a softer version of the same idea.

### 8.1 Recorded deviations

- **Impact (ticket 06).** Kept from the GC: the strength grows with the size of the hit, and nothing fires in replay, pause or the front end. Deviations:
  - **Trigger:** the GC fires on `Collision::AddImpulse` with `|impulse| · massFactor` (×10 against walls), inputs 2..11. The PC has no confirmed collision data yet, so the trigger is the speed-drop rule the PC FF already uses: |velocity| falls by more than 4 m/s in one tick, at least 0.15 s after the last impact (the GC has no minimum gap; its 3 slots per port play the strongest instead). The drop maps linearly to a strength of 0.25 (just over 4 m/s) to 1.0 (16 m/s or more). Ticket 13 may switch to collision events.
  - **Scale:** the GC scale (0.3..2.0) stretches the envelope's time as well as its level, so a hard GC hit lasts up to 1.6 s and a light one 0.24 s. Ours scales the level only: every hit has the same shape, which reads better on a proportional motor and keeps the MW core unchanged.
  - **Shape (rumble-feel ticket 03, ADR 0003):** the GC Small envelope `(0,255)(.05,200)(.07,80)(.8,0)` is no longer used. A hit is a punch and a rattle: the heavy (left) motor plays `ImpactPunchPoints` `(0,255)(.12,255)(.3,0)`, full for 120 ms and over by 0.3 s, and the light (right) motor plays `ImpactRattlePoints` `(0,255)(.05,200)(.12,110)(.55,0)`, which outlasts the punch as a short tail. The heavy motor joins only above a strength of 0.4, so a light hit or a tap on a car is light-motor only. Before this, the MW core played Small on the light motor and the GC's unused Big envelope `(0,255)(.15,255)(.2,120)(1.2,0)` on the heavy motor; Big's 1 s tail kept the heavy motor fading through the low levels where it only wobbles, which blurred the hit itself (`racing-rumble-best-practices.md`). With the motor floor, a fading pulse cuts off once it drops below the floor (10 % heavy, 8 % light, from the calibration), so the felt rattle ends earlier than 0.55 s.
  - **Level:** the strength is a proportional level (times the Impacts setting and Intensity), not on/off above 60/255.
  - **Pause:** running impact pulses stop at once (§8, pause), as the spec asks.
- **Surface (ticket 07).** Code: `src/inc/RumbleSurfaces.h` (id → class, per-class road roll), `RumbleDetectLoadSpike` and `RumbleDetectKerb` in `src/inc/RumbleDetectors.h`. Kept from the GC: bumps and landings come from a per-wheel shock sum (GC Shock Bottom, PC car+0x370), a big one plays the Small envelope, and the road texture follows a 5–50 km/h speed ramp (GC Road Noise). Deviations:
  - **Bumps and landings:** the GC plays Shock Bottom (Small envelope, inputs 1..3 of `0.25 · Σ shock`) every step above its threshold. Ours fires once per rise of the summed car+0x370 over a 1 s running level (0.2 or more, at most every 0.15 s like the PC FF jolt), at a strength of `rise / 4` (the PC FF's own divisor). From 0.5 up it is a landing, with the impact's punch and rattle, gated the same way (the heavy punch above 0.4; Small and Big before rumble-feel ticket 03); below that a bump plays the MW bump knock `(0,255)(.04,255)(.12,0)` rather than the softer GC Shock Sway `(0,70)(.05,15)(.1,0)`, because Shock Sway is below the GC motor's on-level most of the time and would be lost on a proportional motor. Since rumble-feel ticket 04 (ADR 0003) the knock plays on the light motor, and the heavy motor joins only for a bump above 0.85 (`RUMBLE_BUMP_HEAVY_MIN`), above the strongest kerb knock (0.8). Load-spike bumps stay under 0.5, so a road hit hard enough for the heavy motor arrives as a landing and takes the 0.4 hit gate. The first cut of the gate was 0.3, which every kerb knock passes from about 7.5 m/s, so a kerb strip machine-gunned the heavy motor (review of the rumble-feel branch). Whether car+0x370 is a shock impulse or a load is unconfirmed; the running level makes both work.
  - **Kerbs:** the GC road bumps are disabled and tied to METAL_GRATE. Ours: ROUGH_ROAD (id 10, taken as rumble strips) under either axle plays the MW bump knock every 1.4 m of travel (every 0.07 s to 0.15 s; 0.07 s is the GC double road bump's gap), stronger with speed (0.2 at 3 m/s to 0.8 from 30 m/s), silent below 3 m/s. Every kerb knock is light-motor only (under the 0.85 bump heavy gate above), so a strip at racing speed ticks the light motor and leaves the heavy one still. Going up or down a pavement plays nothing: SIDEWALK (16) was first taken as the pavement kerb, but it came and went mid-road in the first live drive, so it is plain road now (`car-snapshot.md` §4). The GC single/double road-bump envelopes are not used: at up to 14 knocks a second the 0.12 s MW knock reads as a continuous rattle.
  - **Road texture:** GC Road Noise is a 100 ms blip re-fired every step (a steady level) scaled by the tyres' per-wheel road noise, and is 0 below 5 km/h. Ours: per-class PS2-style wave records (the MW core's surface table) with speed as x. Since rumble-feel ticket 07 (ADR 0003) tarmac and kerb were the **baseline** on the light motor only, 8 % rising to 10 % by 50 km/h with a faint shimmer, just over the light motor's floor and under every event; the heavy motor plays no road texture there. Since 2026-10-18 (the user's request: the road rumble on smooth road felt too strong and noticeable) tarmac and kerb play no road texture at all, which matches the GC's silence on smooth road better; kerb knocks are events and stay. Later the same day the steady feel on smooth road moved to the tyres (the user's request: a straight should not vibrate, corners should): the **tyre feel** follows how much of the car's weight has moved across to one side and plays a per-surface grip wave on the light motor, up to about 16 %, with tarmac split into plain, wet, concrete and metal so a change of tarmac is felt. The GC has nothing like it; its closest relative is Road Noise scaled by each tyre's road noise, which we don't read. Water keeps the same light hiss under its slow wave. Off-road (dirt, gravel, grass, plants) and water play a steady, speed-scaled heavy roll (no wave: 12 %, just over the heavy floor, rising to 30 % off-road and 34 % in water by 108 km/h), with the wave and the grain on the light motor. Rough (cobbles, stairs, wood, metal grates) is a quick light-motor rattle only. Every road roll fades out to nothing at a standstill and in to full by 5 m/s (18 km/h), like the GC's silence below 5 km/h, and the motor floor cuts it to 0 on the way down: the first live drive felt the standstill baseline as "always on" (fix/idle-rumble). The road roll also plays in the countdown when the car moves, which on the grid it doesn't. Textures get the MW ducking (to 30 % under an impact) and fatigue fade (to 60 % after 3–8 s) instead of the GC's hard 4 s mute after 10 s; the fade stops at the motor floor, so a texture that plays above the floor (the tyre feel in a long corner, the off-road and water roll) is never silenced by the fade alone, while one fading out on its own (slowing to a stop) still cuts to 0 under the floor.
- **Gear knock (ticket 08).** The GC has no knock on a normal shift, only the Gear Grind type. Ours is the MW knock: a `RumbleRamp` from 1.0 down to the preset's floor over its time, Car category (`GearShift` 0-4). Since rumble-feel ticket 04 (ADR 0003) the presets are: low, RT only; medium (the default), a crisp light-motor and RT tick with no heavy share; strong and max, heavy and light motors and RT, as the MW core had them. Trigger: the raw gear field `car+0x434` changing between two valid values (0 R .. 8 seventh), up or down, including neutral and reverse. Nothing knocks on the first tick, after a pause or a gap over 0.25 s, or in the countdown.
- **Engine (ticket 08).** Kept from the GC EngineRev: the input is `rpm / redline` over 0.3..0.9 (`maxRpm = *(car+0x20)+0x1F8`, the same offset the GC divides by). Deviations:
  - **When:** the GC plays EngineRev only in the countdown (race stage 3). Ours plays it there too, as one of the two effects the countdown keeps (light motor 14 % at idle to 22 % near the top of the 0.3..0.9 range). Since rumble-feel ticket 05 (ADR 0003) it plays while driving as the **engine shimmer**, a faint 9 % on the light motor whenever the engine turns in a moving car (any revs, drag races included; added 2026-10-18 at the user's request after the first retune, and silent under 1 m/s at their next request), and above it the **redline hint**: from 85 % of the rev range, 12 % growing to 25 % at the top, so it says "shift now". The hint is silent in drag races (the shift-timing cue is the shift signal there) and in a stopped car (under 1 m/s: revving at the lights, a burnout), which the GC never rumbles for either; the GC has no driving engine texture at all, so the shimmer is a deviation too. Since 2026-10-18 (the user's request: vibration on the gas, relief on lifting) the shimmer is throttle-coupled: off the gas (pedal under 10 %) it stays at 9 %, on the gas it grows with the pedal and a little with the revs to 20 % at full gas and full revs, swelling in over 0.10 s and falling back to 9 % over 0.12 s when the pedal lifts. The swell is a press, not a state: held down, it holds 0.3 s and settles back to 9 % over 0.7 s, so a full-throttle straight is calm (a held swell and a right-trigger throttle hum went after a test drive found them a constant buzz). Later the same day the shimmer and the throttle feel went altogether (the user: "I dont like too much that it vibrates if i just drive straight"); driving, the engine plays only the redline hint, and the tyre feel (road texture above) is the steady feel in corners. That puts it back in line with the GC, which has no driving engine texture.
  - **Shape:** a continuous Car texture on the light motor only (the heavy share went with ticket 05: at these levels it would be under the heavy floor, a wobble rather than a hum) instead of a re-fired (0,45)(.01,1) envelope, so it is ducked by impacts and gets the fatigue fade, down to the light motor's floor and no further, so a long countdown, a long drive or a held redline stays felt. The shimmer and the hint fade separately, so a long cruise doesn't wear down the hint.
- **Countdown (ticket 08).** Only the engine and the road roll play: NOS, the gear knock, the shift-timing cue and every trigger effect are held off (§8, countdown).
- **Shift-timing cue (ticket 12).** Kept from the GC: the Gear Grind trigger, `IsGrindingGears` (the drag HUD's "Missed Shift!"), plays the Miss cue. Deviations: it fires once on the grind's rising edge, not on every timestep while grinding, and only in drag races; its shape is the MW Miss cue (`MissShiftPoints`, both motors and RT), not the GC GearGrind envelope. The Perfect cue (an upshift the game rates "Perfect Shift!", shift bonus above 0.5) has no GC counterpart: the GC never rumbles on a good shift. Good Shift, Short Shift and Over Rev stay silent. See `drag-shift-timing.md`.
- **NOS (ticket 09).** Kept from the GC: one kick per engage, fired by the button-down that actually starts a burn (the PC handler `0x602BD0` has the same "available, then `StartNitrous`" condition as `RacingJoyHandler`), and nothing while the state is merely held. Deviations:
  - **Trigger:** polled, not pushed: the rising edge of the nitrous start tick `car+0x460` (`nos.md`). NOS still burning when driving resumes after a pause or focus loss gets no second kick.
  - **Shape:** the GC NOS envelope `(0,70)(1,1)` at scale 1.9 is a 1.9 s fade, motor on for about 1 s. The MW core's kick is shorter and stronger: heavy motor from 1.0 down to 0.5 over 0.5 s, light motor at 30 % of that, which reads as a shove on a proportional motor.
  - **Sustain:** the GC has none. The MW core adds a faint texture while the burn runs; since rumble-feel ticket 06 (ADR 0003) it is light motor only, 30 % (the MW heavy 15 % is gone, so a long burn doesn't numb the hand), fading to 18 % with the fatigue fade. The kick stays a heavy pulse. It and any running kick stop on the tick the burn ends (button released in burst mode, `nitrousResetMode 0x7FBEDC = 1`, or the charge running out).
