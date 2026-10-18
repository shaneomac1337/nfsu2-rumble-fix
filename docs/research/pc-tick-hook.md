# PC tick hook: `0x406460` and its callers

Date: 2026-10-17. Ticket: `.scratch/ug2-rumble/issues/01-pc-ghidra-project-and-tick-hook.md`. Target: NFSU2 PC v1.2 US `speed2.exe`.

**Credit.** Every function and global name below that is not marked "this note" comes from [troikoss/nfsu2-re](https://github.com/troikoss/nfsu2-re/tree/1087484d3a96cfa9a2a9e3aeea614b878941e053) at `1087484` (MIT). In particular, `OriginalSymbols.ld`, `HumanSteeringFeedback.cpp` (`0x406460`), `HumanSteeringUpdate.cpp` (`0x41dfc0`), `HumanDriverUpdate.cpp` (`0x41e2c0`), `PauseOptions.h` (the per-player settings at `0x83aa64`) and `PauseMenu.h` (the game-flow object at `*0x8900d8`). This note adds the prologue bytes, the caller chain up to the main loop, the game-state gates and the meaning of the state values.

**How it was observed.** Everything here is static: Ghidra 12.1.4, with Capstone 5.0.7 as the second opinion on bytes and call sites. No live session was run, because the game can't be driven without the user. Every item that needs a live check is marked **static only, needs live confirmation**.

---

## 1. Ghidra project

- **Project:** `D:\GhidraProjects\NFSU2` (`NFSU2.gpr`), program `/speed2.exe`.
- **Input:** a copy of `D:\Hry\Need for Speed Underground 2\SPEED2.EXE` at `D:\GhidraProjects\NFSU2_src\speed2.exe`. The game folder was only read.
- **Hash:** the SHA-256 of both the original and the copy is `f9dd86c054878ce6276beb07c1fd61874f7a1e4bf1f241b084c65b73e24168a7`. That matches `docs/tooling.md` and troikoss's reference build ([pc-human-steering.md L3-4](https://github.com/troikoss/nfsu2-re/blob/1087484d3a96cfa9a2a9e3aeea614b878941e053/docs/pc-human-steering.md#L3-L4)).
- **Analysis:** full auto-analysis, giving 15,161 functions.
- **troikoss symbols:**
  - All 818 `name = 0x…;` entries in [`OriginalSymbols.ld`](https://github.com/troikoss/nfsu2-re/blob/1087484d3a96cfa9a2a9e3aeea614b878941e053/src/Platform/Native/OriginalSymbols.ld) are applied as primary labels (source IMPORTED), and all 818 addresses fall inside the image.
  - The file holds several aliases for some addresses (for example `collisionEventOwner890080` and `drivetrainRandom`). Ghidra keeps every alias, and the last one applied is primary.
  - The `.ld` file holds globals only. The function names from troikoss's source comments for the steering and FF chain were added by hand: `HumanSteering_*`, `HumanDriverInput_*`, `FFManager_HasDevice`/`PlayJolt`/`SetRumble`/`SetSurface`, `MoverRaceEntry_QueryFlag5EB420`, `GameSession89E7A0_Query4018F0`/`Query401950`, `IsInputDeviceAssigned`, `IsAnalogInputDevice`, `WheelLength` and `DrivetrainWheel_GetBlendedBasis`.
- **Names added by this note:**
  - `MainLoop5811C0`, `World_Step609CE0`, `World_IsFrozen5EA320`
  - `Replay_BeginFrame581050`, `Replay_EndFrame578E10`
  - `GameFlow_SetState603630`, `GameFlow_Dispatch600FA0`, `GameFlow_State4Handler60B3A0`, `GameFlow_State6Handler606730`
  - `Car_SetDriverType5EBA30`
  - `HumanDriverInput_Construct`, `HumanDriverInput_GetDevice`/`SetDevice`/`SetBrakeHold`
  - `AutoHumanDriverInput_Construct427F20`, `AutoHumanDriverInput_Update4220A0`
  - `gameFlowManagerState8654A4`, `gameFlowStateNames7FA9E0`, `raceStageNames802264`, `gameFlowStateHandlers80214C`
- **Function created:** `0x41e2c0` is reached only through a vtable, so auto-analysis had not made it a function.
- **Markers:** plate comments and `ticket01` bookmarks are on `0x406460`, `0x41dfc0`, `0x41e2c0` and `0x609ce0`. The program is saved.

---

## 2. The three functions

### 2.1 `0x406460` `HumanSteering::UpdateForceFeedback(float input, int device)`

- **Calling convention:** `__thiscall`. ECX is the `HumanSteering*` (the human input +0x220 subobject, `car0` at +0). It takes two stack arguments, `float input` and `int device`, and every exit is `RET 8`. It returns nothing. EBX, ESI and EDI are saved, and it uses an EBP frame with a 16-byte-aligned ESP.
- **Prologue** (Ghidra and Capstone agree; file offset `0x6460`):

  ```
  00406460  55                push ebp
  00406461  8B EC             mov  ebp, esp
  00406463  83 E4 F0          and  esp, 0xFFFFFFF0
  00406466  83 EC 24          sub  esp, 0x24
  00406469  53 56 57          push ebx / push esi / push edi
  0040646C  8B F9             mov  edi, ecx
  0040646E  8B 07             mov  eax, [edi]          ; car0
  00406470  83 78 28 01       cmp  dword [eax+0x28], 1
  ```

  Expected bytes for the byte check: `55 8B EC 83 E4 F0 83 EC 24` (9 bytes).
- **Safe detour length: 6 bytes.** That is three whole instructions (`push ebp; mov ebp,esp; and esp,-16`). None of them is IP-relative, so the stolen bytes run unchanged in a trampoline. 9 bytes (adding `sub esp,0x24`) is also safe.
  - No code reference targets `0x406461`…`0x40646F`. The only references to the function are the two `CALL`s below.
  - No pointer to `0x406460` exists anywhere in the image (raw byte search), so there's no vtable or callback use.
- **Callers.** Capstone found exactly two `E8` calls, the same two Ghidra lists:

  | Call site | Caller | `this` | `input` | `device` |
  |---|---|---|---|---|
  | `0x41e022` | `HumanSteering::Update` `0x41dfc0` | the same `HumanSteering*` | the steering value the keyboard, analog or alternate routine returns | its own `device` argument |
  | `0x4220ce` | `0x4220a0`, the update of car driver type 2 (§3.3) | `this+0x690` (its embedded human input +0x470, then +0x220) | `0.0f` (`push 0`) | `this->vtbl[3]()` → `0x416a10` → embedded human `GetDevice` `0x410460`, the same device |

### 2.2 `0x41dfc0` `HumanSteering::Update(float input, float duration, int device)`

- **Calling convention:** `__thiscall`, ECX = `HumanSteering*`, three stack arguments, `RET 0xC`. It returns the `unsigned short` steering angle (`+0x7c`) in AX.
- **Prologue:** `A1 8C CB 81 00` (`mov eax,[0x81cb8c]`, 5 bytes, absolute operand, so it relocates as is), then `85 C0 56 57 8B 7C 24 14 8B F1`. A 5-byte detour takes exactly the first instruction. The `test eax,eax` that follows sets the flags afterwards, so they aren't disturbed.
- **Caller:** one call, at `0x41e372` in `0x41e2c0`.
- **Body:** it picks alternate (`0x406a40`, when `*0x81cb8c` is set), analog (`0x4061c0`, when `0x5c1000(device)` returns true) or keyboard (`0x416bb0`) steering. It then calls `0x406460(value, device)`, advances the 0.55 s input history, and stores `+0x84`. This matches troikoss's [HumanSteeringUpdate.cpp L275-287](https://github.com/troikoss/nfsu2-re/blob/1087484d3a96cfa9a2a9e3aeea614b878941e053/src/Speed/Indep/Src/Physics/HumanSteeringUpdate.cpp#L275-L287).

### 2.3 `0x41e2c0` `HumanDriverInput::Update(float duration)`

- **Calling convention:** `__thiscall`, ECX = `HumanDriverInput*`, one stack argument, `RET 4`.
- **Reached only through a vtable:** slot 1 (`0x784fcc`) of the human-input vtable `0x784fc8`, which constructor `0x425fc0` writes. Other slots: 3 `GetDevice 0x410460` (`+0x2ac`), 4 `SetDevice 0x410420`, 7 `SetBrakeHold 0x410430` (`+0x2b4`).
- **Prologue:** `51 56 8B F1 83 BE AC 02 00 00 FF`. A 5-byte detour would need 11 bytes (3 instructions). Overwriting the vtable slot `0x784fcc` would be the cleaner way to hook this level, but it isn't needed (§5).
- **What it does:**
  - It returns at once when `device +0x2ac == -1`.
  - It runs pedals `0x407a30` every time.
  - It calls `0x41dfc0` whenever `+0x2f8` is set. The constructor sets `+0x2f8 = 1`, and **nothing else in the image writes it**, so steering and the FF call run every update.
  - It also sets the brake hold `+0x2b4`, gear and clutch, and per-wheel control. This matches [HumanDriverUpdate.cpp L125-173](https://github.com/troikoss/nfsu2-re/blob/1087484d3a96cfa9a2a9e3aeea614b878941e053/src/Speed/Indep/Src/Physics/HumanDriverUpdate.cpp#L125-L173).

---

## 3. Call chain and frequency

### 3.1 The chain

```
MainLoop5811C0 (endless do-while, one pass per rendered frame)
 └─ World_Step609CE0(dt)                   0x581407, at most once per pass
     └─ for each car in *0x890080 list:  car->input30->vtbl[1](dt)   (0x609fc2)
         ├─ type 1 human:  HumanDriverInput::Update 0x41e2c0
         │    └─ HumanSteering::Update 0x41dfc0 → 0x406460(input, device)
         └─ type 2:        0x4220a0 → AI update 0x421030
                                    → embedded human +0x470 vtbl[1] = 0x41e2c0 → … → 0x406460(input, device)
                                    → 0x406460(0.0f, device) directly
```

### 3.2 Frequency: once per rendered frame, not per physics substep

- `0x609ce0` is the only caller of the input-update loop. Its only caller is the main loop at `0x581407`, which calls it at most once per pass.
- Inside `0x609ce0`, the `input30->vtbl[1](dt)` loop is a single pass over the cars, before the later physics and collision calls. It is not inside a substep loop.
- `dt` is the value `0x601a60(...)` returns, which is also stored in `frameDuration865154`. So **`0x406460` fires once per frame per human car, with a variable frame time**. It gets no `dt` itself:
  - the mod should keep its own clock (QPC), or read `*(float*)0x865154` written just before the step;
  - FF timing inside `0x406460` uses `drivetrainClock × drivetrainClockScale`.
- **Static only, needs live confirmation:** the actual rate (it should equal the frame rate) and that no other path steps the world twice in one frame.

### 3.3 Car driver types (`0x5eba30`, this note)

`car->SetDriverType(type)` stores the type at car+0x24, the driver object at car+0x2c and the input at car+0x30 (= driver+8). The input can be:

- type 0: `0x5eb930`
- type 1: human, `0x4266d0` → `0x425fc0`
- **type 2:** `0x4299c0` → `0x427f20`, an AI driver with an embedded human input at +0x470
- type 3: AI, `0x4260b0`
- type 4: `0x426580`
- type 5: `0x426650`

The player update `0x602650` switches a human car to type 2 when the player record's `+0x22c == 3`, and back to type 1 otherwise (`0x5f3010`/`0x5f3080`). The meaning of state 3 is not established. It looks like an autopilot (for example after the finish line).

**Consequence for the detour:** in type 2, `0x406460` runs **twice per frame** for the same car (once with the real input, once with 0.0). The mod must sample the car snapshot only once per frame, for example by keying on the frame counter `collisionFrame7FB724` or the real time.

**Decision (review fix): only driver type 1 rumbles.** Type 2 is an AI driver steering the car with the player's input wrapped inside it, entered from a player state that looks like the autopilot after the finish line, and the GC build plays nothing post-race (`gc-rumble.md` §5.2). So a car whose `car+0x24` is not 1 is treated as not live: `RumbleClassifyDriver` (`src/inc/RumbleGame.h`) turns a Driving or Countdown tick into the silent `autopilot` state, which the telemetry `state` column shows. If the live session finds type 2 while the player still has control, this gate is the one line to revisit.

**Revisited 2026-10-18: a drag race runs in type 2.** The first drag race in telemetry switched to type 2 on the first tick after the green light and stayed there for the whole run while the player shifted (gear changes and shift bonuses logged), so the mod played nothing. In a drag race the game steers for the player, which fits an AI driver wrapping the human input. Type 2 has not been seen outside a drag race. `RumbleClassifyDriver` now lets type 2 drive when the drag flag is set. Still open: whether the car stays in type 2 after the drag finish line, which would let the drag feel run on until the results screen.

### 3.4 Where it fires

These are the gates in `MainLoop5811C0` that come before `World_Step609CE0` (`0x581306`…`0x581407`):

1. `0x5f00f0()` on `0x89cf48` is false (no network session or network replay state) and `gameFlow->state0 == 6` → **no world step**.
2. `*0x8654A4 != 6` (not `GAMEFLOW_STATE_RACING`) → front-end frame, **no world step**.
3. `World_IsFrozen5EA320(*0x890080)` is true (a timer at `+0xfc`, the debug freeze `0x890084` or `+0x100`, unless `0x890088` is set) → **no world step**.
4. `gameFlow->state0 == 1` → **no world step**.
5. `replay +0x1c != 0` → **no world step** this frame. `Replay_BeginFrame581050` sets `+0x1c` on 3 of every 4 frames while slow motion is on (`+0x18`), and on every frame once playback has hit the end (`+0x14`).
6. Otherwise: `World_Step609CE0(dt)`, so `0x406460` fires.

| Situation | `0x406460` fires? | Why | How observed |
|---|---|---|---|
| Race (green light onward) | Yes, every frame | flow 4, GameFlowManager 6 | static only, needs live confirmation |
| Free roam | Yes, every frame (expected) | The world-step path has no race-vs-free-roam branch | static only, needs live confirmation |
| Pre-race countdown (`RACE_STAGE_COUNTDOWN`) | Yes, every frame | The world steps. The car is held by the brake hold `+0x2b4`, which the constructor sets when `*raceStatus890118 != 4`, while `+0x2f8` keeps steering and FF running | static only, needs live confirmation |
| Pause menu, offline | **No** | Pause moves flow to state 6 (§4.2), and gate 1 skips the world step | static only, needs live confirmation |
| Pause menu, online | Yes | Gate 1 is bypassed. The world keeps stepping and the human input brakes the car (`HumanDriverInput.cpp`, `QueryState5F00F0() && *gameFlow == 6`). The FF itself bails because flow != 4 | static only |
| Replay playback | **Most likely yes**, except on slow-motion skip frames and at the end | Replays re-simulate (events are stamped with sim frames and re-applied, [ReplayEvents.cpp](https://github.com/troikoss/nfsu2-re/blob/1087484d3a96cfa9a2a9e3aeea614b878941e053/src/Speed/Indep/Src/Frontend/ReplayEvents.cpp)). The world-step gate only skips on `replay+0x1c`. During playback the step `dt` comes from the replay stream (`0x5ea360`: `*replay != 0` → `0x5790e0(8,1)`) | static only, needs live confirmation |
| FE car preview, garage, menus | **No** | `*0x8654A4 == 3` (`IN_FRONTEND`), gate 2 | static only, needs live confirmation |
| Loading, NIS, frozen world | No | gates 2 and 3 | static only |

---

## 4. Driving / paused gate

### 4.1 What each candidate is

- **`*0x8654A4`** is the GameFlowManager state. Its debug names sit at `0x7fa9e0` (this note):

  | Value | Name |
  |---|---|
  | 0 | `NONE` |
  | 1 | `LOADING_FRONTEND` |
  | 2 | `UNLOADING_FRONTEND` |
  | 3 | `IN_FRONTEND` |
  | 4 | `LOADING_REGION` |
  | 5 | `LOADING_TRACK` |
  | 6 | **`RACING`** |
  | 7 | `UNLOADING_TRACK` |
  | 8 | `UNLOADING_REGION` |
  | 9 | `EXIT_DEMO_DISC` |

  - The main loop treats `!= 6` as a front-end frame.
  - NFSU-XI's `== 3` test is inside `#ifdef GAME_UG`, so it is the UG1 value ([dllmain.cpp L1979-1982](https://github.com/xan1242/NFSU-XtendedInput/blob/0b88532a99a06334e2385a5f251ea502dd9d7555/dllmain.cpp#L1979-L1982)). On UG2, 3 means "in the front end".
  - **It stays 6 while paused**, so it can't be the pause gate.
- **`gameFlow8900D8`** is a *pointer* to the in-game flow object (`GameFlow8900D8` in troikoss's `PauseMenu.h`). The test is `**(int**)0x8900D8 == 4`, and the pointer can be null.
  - Messages are dispatched through the handler table `0x80214c[state0]`.
  - The state-4 handler `0x60b3a0`, on messages 7, 0xd, 0x11, 0x12, 0x13 and 0x14 (pause and in-game dialog requests), saves the current state in `+0x24` and moves to **state 6**.
  - The state-6 handler `0x606730` returns to `+0x24` or to 4.
  - troikoss's pause menu tests `state0 == 6 && value24 == 4` ("paused from driving").
  - So **4 = in game, live** and **6 = in-game menu or pause**.
- **`raceStatus890118`** is a pointer to the race state. Its `[0]` is the race stage, named by the unreferenced table at `0x802264`:

  | Value | Name |
  |---|---|
  | 0 | `NONE` |
  | 1 | `FLYBY` |
  | 2 | `PRERACE` |
  | 3 | `COUNTDOWN` |
  | 4 | `RACING` |

### 4.2 Decision

The game layer reports, in this order:

| State | Test |
|---|---|
| Not in game (menus, garage, FE car preview, loading) | `*(int*)0x8654A4 != 6` |
| Paused / in-game menu | `p = *(int**)0x8900D8; !p \|\| *p != 4` (offline the tick doesn't fire anyway; online it does) |
| Replay | `*(int**)0x8650B8 != 0 && **(int**)0x8650B8 != 0` (replay object field 0, set by `0x581050` for frames inside the playback window). **Candidate only, needs live confirmation**: watch it during a replay and during live driving with recording on. |
| Pre-race intro | `p = *(int**)0x890118; p && (*p == 1 \|\| *p == 2)` (FLYBY / PRERACE). Silent: the GC rumbles nowhere in the intro (`gc-rumble.md` §5.2). |
| Countdown | `p && *p == 3` (COUNTDOWN). Spec rule: the engine and the road roll only. |
| Driving | Otherwise (stage 4 = RACING, or a free-roam value still to be confirmed live) |

Gate the mod on **`*0x8900D8 == 4` (deref), with `*0x8654A4 == 6` as a cheap sanity check**. It is the same gate the game's own FF uses (`0x4064a4`). The tick doesn't fire in the front end or in an offline pause, so the watchdog stops the motors there. The explicit state test covers the online pause and any frame that slips through.

**Free roam's race stage is unknown.** Treat any stage outside 1-3 as driving, and confirm it live.

---

## 5. Early returns in `0x406460` and where the detour reads the car

In order, from `0x40646c`. All of them jump to the common epilogue `0x4069db`:

| # | Address | Test | Fails when |
|---|---|---|---|
| 1 | `0x406470` | `car0->+0x28 == 1` (`moverType28`, human car) | Not a human car |
| 2 | `0x40647a` | `car0->+0x18 != 0` (`raceEntry18`) | No race entry |
| 3 | `0x406485` | `*0x870760 != 0` (FF manager) | No FF manager |
| 4 | `0x406497` | `HasDevice 0x5bfd70(device)` | No FF device. **Always the case under XtendedInput 2.7**, which kills DirectInput enumeration |
| 5 | `0x4064a4` | `gameFlow8900D8 != 0 && *gameFlow8900D8 == 4` | Not in game-flow state 4 |

After those five come the "stop all effects" branches (`0x40692a`), not returns:

- `0x5eb420(raceEntry)` returns 0. That is `playerSettings83AA64[raceEntry->index10].value4`, the player's **pause-menu "Feedback" option** ([PauseOptions.h](https://github.com/troikoss/nfsu2-re/blob/1087484d3a96cfa9a2a9e3aeea614b878941e053/src/Speed/Indep/Src/Frontend/PauseOptions.h), toggled by `0x49b260`).
- `0x4018f0()` is true: `0x89e7a0+0x38` (`gameFlag89E7D8`) or `0x890108`, troikoss's mode group 2.

**Where the detour reads the car:**

- At entry, `ECX` is the `HumanSteering*` and `car = *(MoverModeOwner**)ECX`, readable before any of the checks above.
- The detour should apply checks 1 and 2 itself: `car+0x28 == 1`, because the type-2 path passes the same car, and it is a cheap guard against non-human cars; and `car+0x18 != 0`.
- It then reads the snapshot (fault-protected), runs the rumble core, and **always** tail-calls the original `0x406460` with the unchanged ECX and arguments, so checks 3-5 and a real FF wheel behave as before.
- `device` (the second stack argument, `[esp+8]` at entry) is the input-device slot the pad selection needs (§6 item 11 of `nfsu2-rumble.md`).
- The Feedback option (`0x83aa68`) is ignored, as ADR 0001 decides.

---

## 6. For the next tickets

- **Detour:** `0x406460`, 6 stolen bytes `55 8B EC 83 E4 F0`, byte check on `55 8B EC 83 E4 F0 83 EC 24`, `__thiscall`, `RET 8`.
- **Read once per frame:** de-duplicate the type-2 double call. Ticket 04 keys it on the main-loop counter `*0x7FB724`; the car fields and their status are in `car-snapshot.md`.
- **Gates:** `*0x8654A4 == 6`, `**0x8900D8 == 4`, the replay candidate `**0x8650B8`, and the race stage `**0x890118` (3 = countdown).
- **Unconfirmed, needs a live session** (x32dbg breakpoint counter on `0x406460`, or a Frida `Interceptor.attach` logging `device`, `**0x8900D8`, `**0x890118`, `*0x8654A4` and `**0x8650B8` per call):
  - the call rate and that it equals the frame rate;
  - firing in free roam and the free-roam race stage;
  - firing during the countdown;
  - not firing when paused offline;
  - firing during replay playback, and the replay flag's value;
  - the meaning of type 2 / player state 3 (the mod keeps type 2 silent, §3.3).
