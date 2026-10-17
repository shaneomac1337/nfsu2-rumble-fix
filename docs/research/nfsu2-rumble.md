# NFSU2 controller rumble: research and plan

Date: 2026-10-17. Target: NFSU2 PC v1.2 US `speed2.exe`, 4,800,512 bytes. Research only. Nothing in `D:\Hry\Need for Speed Underground 2` was changed.

Sources were pinned at these commits, and every link below points into them:

| Repo | Commit | Short name |
|---|---|---|
| [shaneomac1337/NFS-XtendedInput](https://github.com/shaneomac1337/NFS-XtendedInput) | `b5aa64c` | **fork** |
| [xan1242/NFS-XtendedInput](https://github.com/xan1242/NFS-XtendedInput) | master `60958fc`, `rumble-test` `a10b298`, `v1-last` `6c8248d` | **upstream** |
| [xan1242/NFSU-XtendedInput](https://github.com/xan1242/NFSU-XtendedInput) | `0b88532` (tag 2.7 = `0e1d614` + a README edit) | **NFSU-XI** |
| [troikoss/nfsu2-re](https://github.com/troikoss/nfsu2-re) | `1087484` (2026-10-12) | **troikoss** |
| [cobanov/nfsu2-decomp](https://github.com/cobanov/nfsu2-decomp) | `8415642` | **cobanov** |
| [yugecin/nfsu2-re](https://github.com/yugecin/nfsu2-re) | `192090c` | **yugecin** |

**The exe matches the reference build.** The installed exe's SHA-256 is `f9dd86c054878ce6276beb07c1fd61874f7a1e4bf1f241b084c65b73e24168a7`, computed read-only with `sha256sum`. It is the same build troikoss documents as "UG2 PC v1.2 `speed2.exe`" ([pc-collision-notifications.md L3-4](https://github.com/troikoss/nfsu2-re/blob/1087484d3a96cfa9a2a9e3aeea614b878941e053/docs/pc-collision-notifications.md#L3-L4)). So troikoss's addresses apply directly to this exe. NFSU-XI's UG2 addresses also target v1.2 US. That is not stated in its code, but the user runs it on this exe.

---

## 1. Summary and recommendation

- **Nobody has built UG2 rumble yet.** Upstream NFS-XtendedInput has no UG1/UG2 code on any branch, and the rewrite is not public (§3.1). NFSU-XI 2.7 has a `// TODO: bring rumble/vibration function` and no feedback code ([dllmain.cpp L6](https://github.com/xan1242/NFSU-XtendedInput/blob/0b88532a99a06334e2385a5f251ea502dd9d7555/dllmain.cpp#L6)). PCGamingWiki lists XtendedInput's "Controller vibration is not supported" and "impulse triggers = false" ([PCGW wikitext via API](https://www.pcgamingwiki.com/w/api.php?action=parse&page=Need_for_Speed:_Underground_2&prop=wikitext&format=json)).
- **UG2 has no console-style `IFeedback` on PC.** Its feedback path is a DirectInput wheel FFB manager reached through the pointer at `0x870760`. The manager is driven by `HumanSteering::UpdateForceFeedback` at `0x406460`, which `HumanSteering::Update` at `0x41dfc0` calls on every steering update ([troikoss HumanSteeringFeedback.cpp L47-163](https://github.com/troikoss/nfsu2-re/blob/1087484d3a96cfa9a2a9e3aeea614b878941e053/src/Speed/Indep/Src/Physics/HumanSteeringFeedback.cpp#L47-L163), [HumanSteeringUpdate.cpp L275-288](https://github.com/troikoss/nfsu2-re/blob/1087484d3a96cfa9a2a9e3aeea614b878941e053/src/Speed/Indep/Src/Physics/HumanSteeringUpdate.cpp#L275-L288)). The MW trick of implementing the game's interface therefore does not carry over. The `0x406460` routine is the natural UG2 equivalent of MW's `LocalPlayer::DoFFB`: a once-per-update callback that is handed the player car (`this->car0`) and the device index.
- **Recommendation: approach (C), a standalone `NFSU2_Rumble.asi`.**
  - It hooks `0x406460` as its tick and car source, reads UG2 telemetry from the car object, and drives XInput or Windows.Gaming.Input with the MW mixer, envelopes and trigger code.
  - It runs alongside the stock XtendedInput 2.7 binary, which never calls `XInputSetState` (§4.4).
  - Move the game-agnostic half of `NFS_XtendedInput_Rumble.h` into a shared core header, so MW and UG2 use the same mixer.
  - Keep (A), a fork of NFSU-XI 2.7, as the fallback if tight integration turns out to matter (pad selection, omni mode). Do not do (B).
- **Key unknowns.**
  - How often `0x406460` fires, and whether it fires in replays and pauses.
  - Where the NOS-engaged flag, per-wheel tyre slip and live RPM live.
  - What the collision callbacks' arguments are.
  - Whether the NFSU2 Wheel Fix (`ffb.asi`, closed source) hooks the same function.
  - All of these need Ghidra work on `speed2.exe`. The tooling for it is ready (§7).

---

## 2. How MW rumble works in the fork

There are 9 commits ahead of upstream: `4c1ec73`, `fb02d7d`, `e141fe5`, `d040846`, `22d9d79`, `a4b123c`, `5751d46`, `f066ee7` and `b5aa64c` ([compare](https://github.com/xan1242/NFS-XtendedInput/compare/master...shaneomac1337:NFS-XtendedInput:master)). Net diff: `NFS_XtendedInput_Rumble.h` adds 1,299 lines, `Main.hpp` changes by +74/-7, `Definitions.h` gains 11 lines, `dllmain.cpp` 6, and the MW ini 16.

### 2.1 How the game reaches it

- **The game asks the device for an interface.** It calls `InputDevice::GetInterfaces` for the `IFeedback` interface and then feeds it console FFB events every sim tick (`LocalPlayer::DoFFB @ 0x6EE490`) and on collisions (`LocalPlayer::OnCollision`). The PC build ships those methods as empty stubs ([Rumble.h L13-22](https://github.com/shaneomac1337/NFS-XtendedInput/blob/b5aa64ca241c43ad2fbab316896f2ccf43efea96/src/NFS_XtendedInput_Rumble.h#L13-L22)). xan1242 described the same plan in 2022: the `IFeedback` object sits at device +0x2C and the PC vtable is mostly empty ([issue #10, comment of 2022-07-12](https://github.com/xan1242/NFS-XtendedInput/issues/10)). He then stubbed it on `rumble-test` ([a10b298](https://github.com/xan1242/NFS-XtendedInput/commit/a10b298892ef0fec0e996ce75c819f6d24990244)).
- **The fork embeds its own `IFeedback` in XtendedInput's `InputDevice` at +0x2C.**
  - The member is declared at [Main.hpp L1103](https://github.com/shaneomac1337/NFS-XtendedInput/blob/b5aa64ca241c43ad2fbab316896f2ccf43efea96/src/Main.hpp#L1103), and a static assert at [L1385](https://github.com/shaneomac1337/NFS-XtendedInput/blob/b5aa64ca241c43ad2fbab316896f2ccf43efea96/src/Main.hpp#L1385) pins the offset.
  - It is registered in the device's UTL::COM list under IHandle `0x621E10` ([Main.hpp L1121-1122](https://github.com/shaneomac1337/NFS-XtendedInput/blob/b5aa64ca241c43ad2fbab316896f2ccf43efea96/src/Main.hpp#L1121-L1122), [Definitions.h L30-31](https://github.com/shaneomac1337/NFS-XtendedInput/blob/b5aa64ca241c43ad2fbab316896f2ccf43efea96/src/Definitions.h#L30-L31)).
  - `GetInterfaces` returns it ([Main.hpp L1358](https://github.com/shaneomac1337/NFS-XtendedInput/blob/b5aa64ca241c43ad2fbab316896f2ccf43efea96/src/Main.hpp#L1358)).
  - Commit `4c1ec73` restores the missing `DeviceHasAnyActivity` vtable slot for MW, so later slots line up ([4c1ec73](https://github.com/shaneomac1337/NFS-XtendedInput/commit/4c1ec73445a5e699cdfb102f6aaf063f7cfc80f4)).
- **The class's vtable mirrors the game's 15-slot `IFeedback`** (MW v1.3 vtable `0x8A7BD4`) ([Rumble.h L714-719](https://github.com/shaneomac1337/NFS-XtendedInput/blob/b5aa64ca241c43ad2fbab316896f2ccf43efea96/src/NFS_XtendedInput_Rumble.h#L714-L719)). The slots are `ScalarDtor`, `PauseEffects`, `ResumeEffects`, `ResetEffects`, `BeginUpdate`, `EndUpdate`, `UpdateRoadNoise`, `UpdateTireSkid`, `UpdateTireSlip`, `UpdateRPM`, `UpdateShiftPotential`, `UpdateNOS`, `UpdateEngineBlown`, `UpdateShifting` and `ReportCollision` ([L921-1259](https://github.com/shaneomac1337/NFS-XtendedInput/blob/b5aa64ca241c43ad2fbab316896f2ccf43efea96/src/NFS_XtendedInput_Rumble.h#L921-L1259)).
- **`RumbleInstallPatches` makes two code patches** ([L207-220](https://github.com/shaneomac1337/NFS-XtendedInput/blob/b5aa64ca241c43ad2fbab316896f2ccf43efea96/src/NFS_XtendedInput_Rumble.h#L207-L220)), called from [Main.hpp L2059](https://github.com/shaneomac1337/NFS-XtendedInput/blob/b5aa64ca241c43ad2fbab316896f2ccf43efea96/src/Main.hpp#L2059):
  - It redirects two jumps in `DoFFB` (`0x6EE7F0` and `0x6EE7FF`) so `UpdateShifting` also runs for player cars.
  - It NOPs the `je` at `0x6F23EA` in `OnCollision` that tests the save's hidden Rumble byte.
- **Lifecycle hooks:**
  - The watchdog runs from `PollDevice` ([Main.hpp L1168](https://github.com/shaneomac1337/NFS-XtendedInput/blob/b5aa64ca241c43ad2fbab316896f2ccf43efea96/src/Main.hpp#L1168)).
  - Focus, close and destroy handling is in `CustomWndProc` ([Main.hpp L1708](https://github.com/shaneomac1337/NFS-XtendedInput/blob/b5aa64ca241c43ad2fbab316896f2ccf43efea96/src/Main.hpp#L1708)).
  - The motors are stopped on DLL detach ([dllmain.cpp L26-30](https://github.com/shaneomac1337/NFS-XtendedInput/blob/b5aa64ca241c43ad2fbab316896f2ccf43efea96/src/_win32/dllmain.cpp#L26-L30)).
  - The `[Rumble]` ini section is parsed at [Main.hpp L1794](https://github.com/shaneomac1337/NFS-XtendedInput/blob/b5aa64ca241c43ad2fbab316896f2ccf43efea96/src/Main.hpp#L1794).
  - The last active pad for omni mode is recorded at [Main.hpp L304](https://github.com/shaneomac1337/NFS-XtendedInput/blob/b5aa64ca241c43ad2fbab316896f2ccf43efea96/src/Main.hpp#L304).

### 2.2 Telemetry it reads (MW-specific)

| Data | Source |
|---|---|
| Player simable | `GameFlowManager` status `0x925E90` == 6, player list `0x92D84C`/count `0x92D854`, `IPlayer::GetSimable` vslot +0x04 ([L254-259](https://github.com/shaneomac1337/NFS-XtendedInput/blob/b5aa64ca241c43ad2fbab316896f2ccf43efea96/src/NFS_XtendedInput_Rumble.h#L254-L259)) |
| Interfaces | UTL::COM `IList::Find` `0x5D59F0`, with IHandles `ISuspension 0x404040`, `IRigidBody 0x4039F0`, `IVehicle 0x4040E0`, `IInput 0x403F90` ([Definitions.h L30-41](https://github.com/shaneomac1337/NFS-XtendedInput/blob/b5aa64ca241c43ad2fbab316896f2ccf43efea96/src/Definitions.h#L30-L41)) |
| Speed, pedals, velocities, per-wheel ground/compression/slip/skid/angular velocity | `IVehicle` +0x98, `IInput::GetControls` +0x14/0x18/0x1C, `IRigidBody` +0x24/0x28, `ISuspension` +0x08/0x24/0x28/0x30/0x38/0x50 ([L261-292](https://github.com/shaneomac1337/NFS-XtendedInput/blob/b5aa64ca241c43ad2fbab316896f2ccf43efea96/src/NFS_XtendedInput_Rumble.h#L261-L292)), wrapped in SEH ([L294-300](https://github.com/shaneomac1337/NFS-XtendedInput/blob/b5aa64ca241c43ad2fbab316896f2ccf43efea96/src/NFS_XtendedInput_Rumble.h#L294-L300)) |
| Sim clock | `0x9885D8` ([L321](https://github.com/shaneomac1337/NFS-XtendedInput/blob/b5aa64ca241c43ad2fbab316896f2ccf43efea96/src/NFS_XtendedInput_Rumble.h#L321)) |
| Surfaces | Attrib `SimSurface` FFB_ROLL/SKID/SLIP wave records via `Attrib::Instance::GetAttributePointer 0x454810` and `FindCollection 0x455FD0` ([L323-337](https://github.com/shaneomac1337/NFS-XtendedInput/blob/b5aa64ca241c43ad2fbab316896f2ccf43efea96/src/NFS_XtendedInput_Rumble.h#L323-L337), [L492-545](https://github.com/shaneomac1337/NFS-XtendedInput/blob/b5aa64ca241c43ad2fbab316896f2ccf43efea96/src/NFS_XtendedInput_Rumble.h#L492-L545)) |
| Collisions | `Sim::Collision::Info` (0x80 bytes) passed to `ReportCollision` ([L694-712](https://github.com/shaneomac1337/NFS-XtendedInput/blob/b5aa64ca241c43ad2fbab316896f2ccf43efea96/src/NFS_XtendedInput_Rumble.h#L694-L712)) |
| NOS, shifting, shift potential, engine blown, RPM | pushed by `DoFFB` through the vtable ([L1193-1200](https://github.com/shaneomac1337/NFS-XtendedInput/blob/b5aa64ca241c43ad2fbab316896f2ccf43efea96/src/NFS_XtendedInput_Rumble.h#L1193-L1200)) |

### 2.3 Output path

- **Main motors** go through XInput `XInputSetState`. Values are rounded to 1 % steps and only sent when they change. Omni mode routes to the last active pad ([`IFeedback::Send` L847-904](https://github.com/shaneomac1337/NFS-XtendedInput/blob/b5aa64ca241c43ad2fbab316896f2ccf43efea96/src/NFS_XtendedInput_Rumble.h#L847-L904)).
- **Impulse triggers** go through Windows.Gaming.Input, loaded at runtime from `combase.dll`. "Auto" mode needs exactly one non-Steam pad ([`RumbleWGI` L74-197](https://github.com/shaneomac1337/NFS-XtendedInput/blob/b5aa64ca241c43ad2fbab316896f2ccf43efea96/src/NFS_XtendedInput_Rumble.h#L74-L197)).

### 2.4 Game-agnostic vs MW-specific parts of `Rumble.h`

| Part | Lines | Reusable for UG2? |
|---|---|---|
| Config globals, categories, ducking/fatigue constants | [L29-58](https://github.com/shaneomac1337/NFS-XtendedInput/blob/b5aa64ca241c43ad2fbab316896f2ccf43efea96/src/NFS_XtendedInput_Rumble.h#L29-L58) | Yes |
| Timer, percent rounding, WGI trigger backend, `RumbleStopAllPads` | [L63-205](https://github.com/shaneomac1337/NFS-XtendedInput/blob/b5aa64ca241c43ad2fbab316896f2ccf43efea96/src/NFS_XtendedInput_Rumble.h#L63-L205) | Yes (uses `MAX_CONTROLLERS` and `bXInputOmniMode` from XtendedInput) |
| `RumbleInstallPatches`, vehicle access, Attrib surfaces | [L207-337](https://github.com/shaneomac1337/NFS-XtendedInput/blob/b5aa64ca241c43ad2fbab316896f2ccf43efea96/src/NFS_XtendedInput_Rumble.h#L207-L337) | No, MW only |
| Telemetry logger | [L339-447](https://github.com/shaneomac1337/NFS-XtendedInput/blob/b5aa64ca241c43ad2fbab316896f2ccf43efea96/src/NFS_XtendedInput_Rumble.h#L339-L447) | File plumbing yes; columns and the surface dump no |
| Shift presets, envelopes, `RumbleWave` sampling, effect thresholds, `RumbleRamp`, `RumblePulse`, `RumbleTextureState`, `RumbleMixer` | [L449-689](https://github.com/shaneomac1337/NFS-XtendedInput/blob/b5aa64ca241c43ad2fbab316896f2ccf43efea96/src/NFS_XtendedInput_Rumble.h#L449-L689) | Yes, except `RumbleWave::Add`, which reads MW Attrib records |
| `COLLISION_INFO`, IFeedback vtable shape, `ReportCollision` formulas | [L694-1296](https://github.com/shaneomac1337/NFS-XtendedInput/blob/b5aa64ca241c43ad2fbab316896f2ccf43efea96/src/NFS_XtendedInput_Rumble.h#L694-L1296) | The logic in `Send`, `Watchdog`, `UpdateBumps`, `MixTyres`, `MixTriggers`, `UpdateCarEffects` and `EndUpdate` is reusable if fed a neutral state struct. The vtable shape and `COLLISION_INFO` are MW only. |

**Estimate:** about 55-60 % of the file (around 700 lines) is reusable once the effect logic is lifted out of the `IFeedback` class into a "feed me a `RumbleVehicleState` plus events" core.

---

## 3. UG2 input architecture, from the sources

### 3.1 Upstream NFS-XtendedInput has no UG1/UG2 support

- **No branch has UG code.** The branches are `master`, `rumble-test` and `v1-last`, and none contains `GAME_UG`, `UG2` or `Underground` under `src/`. The only mention is a README link to the old repo ([README L18](https://github.com/xan1242/NFS-XtendedInput/blob/60958fc1928308023457e3ae94a2f3e79cf3c9b5/README.md#L18)).
- **Supported games are listed in the build configs.** They are Carbon, MW, ProStreet, UC and World, each with a Win7 variant (the `ProjectConfiguration` entries in `src/NFS_XtendedInput.vcxproj`), and there are matching `data/Config-*` folders.
- **There are no PRs for UG.** The only PRs are #118, #47, #24 and #21 ([PR list](https://github.com/xan1242/NFS-XtendedInput/pulls?q=is%3Apr)).
- **The rewrite is not public.**
  - Issue #100 (2025-05-14) says issues wait for the rewrite ([#100](https://github.com/xan1242/NFS-XtendedInput/issues/100)). The NFSU-XI README says that repo "will be merged with NFS_XtendedInput … currently undergoing a major rewrite" ([NFSU-XI README L1-7](https://github.com/xan1242/NFSU-XtendedInput/blob/0b88532a99a06334e2385a5f251ea502dd9d7555/README.md#L1-L7)).
  - Both repos were last pushed on 2025-05-14 (`gh api repos/xan1242/...` `pushed_at`).
  - Users asking where the new project is have had no answer ([#109](https://github.com/xan1242/NFS-XtendedInput/issues/109), [#110](https://github.com/xan1242/NFS-XtendedInput/issues/110)).
  - **Conclusion:** the rewrite cannot be used for UG2 today.
- **Rumble requests exist for both repos.** NFSU-XI [#16](https://github.com/xan1242/NFSU-XtendedInput/issues/16) is "Vibration Support?". xan1242 replied that it is "a common goal for both projects" and pointed to NFS-XI #10.

### 3.2 How NFSU-XtendedInput 2.7 hooks UG2

The game is built with `GAME_UG2` ([vcxproj configs Debug/Release-UG2(-Win7)](https://github.com/xan1242/NFSU-XtendedInput/blob/0b88532a99a06334e2385a5f251ea502dd9d7555/NFSU_XtendedInput.vcxproj#L4-L35)). The plugin does not replace a device class. It works at the joystick-event level, the older engine design (ScannerConfig tables of `JOY_EVENT_*` handlers). Addresses are in [NFSU2_Addresses.h](https://github.com/xan1242/NFSU-XtendedInput/blob/0b88532a99a06334e2385a5f251ea502dd9d7555/NFSU2_Addresses.h); the hooks are in `Init()` ([dllmain.cpp L2010-2081](https://github.com/xan1242/NFSU-XtendedInput/blob/0b88532a99a06334e2385a5f251ea502dd9d7555/dllmain.cpp#L2010-L2081)).

| Hook | Address | What it does |
|---|---|---|
| `FindScannerConfig` → custom | `0x572120` JMP | Supplies its own ScannerConfig table (handlers for each `JOY_EVENT`) |
| Win32 cursor injection | CALL at `0x581470` |  |
| Cursor hide off | JMP `0x5D268C`→`0x5D269C` |  |
| PC_CURSOR texture off | write `0x50B4EA` |  |
| Wheel readout disabled | NOP 5 at `0x5D2C83` | "disable wheel readout to prevent spamming" ([f43a1c7](https://github.com/xan1242/NFSU-XtendedInput/commit/f43a1c76bf42f10fe96cf494c10090c290dcdfbb), address fixed in [086d038](https://github.com/xan1242/NFSU-XtendedInput/commit/086d038bd5076ceaa70536aff6ef8290c7cbd7fc)) |
| Steering handler | pointers at `0x41E083`/`0x41E09A` | `RealDriver_JoyHandler_Steer` plus a dummy; steering axis at RealDriver +0x2C8 |
| DInput event generation killed | JMP `0x5C19D7`→`0x5C20D4` |  |
| **DInput enumeration killed** | JMP `0x5D04B3`→`0x5D04C8` | "kills DInput enumeration COMPLETELY -- even the keyboard" ([L2063-2064](https://github.com/xan1242/NFSU-XtendedInput/blob/0b88532a99a06334e2385a5f251ea502dd9d7555/dllmain.cpp#L2063-L2064)) |
| Joy buffer read killed | JMP `0x5CFD7D`→`0x5CFFDE` |  |
| `ActualReadJoystickData` → `ReadControllerData` | CALL at `0x5D2C97` |  |
| KB init | CALL at `0x57ED80` |  |
| WndProc | pointer at `0x5D25A5` | Swapped for `CustomWndProc`, chaining to the original |

Globals: `GAMEFLOWMANAGER_STATUS 0x8654A4`, `JOYSTICKTYPE_P1/P2 0x864788/0x864789`, `DEVICE_COUNT 0x870764`, `GAME_HWND 0x870990`, `JOY2 0x865768`.

**Pad mapping is fixed.** P1 reads XInput pad 0 and P2 reads pad 1 ([L1500](https://github.com/xan1242/NFSU-XtendedInput/blob/0b88532a99a06334e2385a5f251ea502dd9d7555/dllmain.cpp#L1500), [L1536](https://github.com/xan1242/NFSU-XtendedInput/blob/0b88532a99a06334e2385a5f251ea502dd9d7555/dllmain.cpp#L1536)). The code never calls `XInputSetState` (grep at `0b88532`).

**Consequence:** with 2.7 loaded, DirectInput enumeration never runs, so the game's FFB manager (§3.3) most likely never finds a device. UNVERIFIED: whether `*0x870760` stays null or `HasDevice` returns false. Either way, the game's own FFB calls are dead code under XtendedInput. A rumble mod has to supply its own decisions, or fake a device and catch the manager calls.

### 3.3 UG2's own feedback path (DirectInput FFB, wheel-oriented)

Source: troikoss, a verified reconstruction of v1.2.

- **Manager.** The FFB manager object is reached through the pointer `*0x870760` ([OriginalSymbols.ld L749](https://github.com/troikoss/nfsu2-re/blob/1087484d3a96cfa9a2a9e3aeea614b878941e053/src/Platform/Native/OriginalSymbols.ld#L749)). Its methods are not recovered but have known addresses and argument shapes ([ForceFeedback.h](https://github.com/troikoss/nfsu2-re/blob/1087484d3a96cfa9a2a9e3aeea614b878941e053/src/Speed/Indep/Src/Physics/ForceFeedback.h)):
  - `HasDevice 0x5BFD70`
  - `IsEffectActive 0x5BFD90` and `0x5C9040`
  - `Stop 0x5BFE00`, `0x5BFE70`, `0x5CD850`, `0x5CD910`, `0x5CD9D0`, `0x5CDBB0`
  - `Play 0x5C9150`, `SetConstant 0x5C9550`, `SetSpring 0x5C9590`, `PlayJolt 0x5C9760`, `SetRumble 0x5C9D90`, `SetSurface 0x5C9FD0`, `Start 0x5CDA10`
- **Driver.** `HumanSteering::UpdateForceFeedback(float input, int device)` at `0x406460` ([HumanSteeringFeedback.cpp L47-163](https://github.com/troikoss/nfsu2-re/blob/1087484d3a96cfa9a2a9e3aeea614b878941e053/src/Speed/Indep/Src/Physics/HumanSteeringFeedback.cpp#L47-L163)). It only acts for a human car (`car+0x28 == 1`) with an FF device while game flow `*0x8900D8 == 4`. When active it does the following:
  - centring and steering torque from the front wheels' lateral force;
  - a spring that weakens with speed (`|velocity| / 13`);
  - a **jolt when speed drops by more than 4 m/s** (minimum interval 0.15 s), which works as a collision proxy ([L105-118](https://github.com/troikoss/nfsu2-re/blob/1087484d3a96cfa9a2a9e3aeea614b878941e053/src/Speed/Indep/Src/Physics/HumanSteeringFeedback.cpp#L105-L118));
  - a **jolt from wheel load**, the sum of 4 floats at car+0x370 above 0.05, which works as a bump/landing proxy ([L119-130](https://github.com/troikoss/nfsu2-re/blob/1087484d3a96cfa9a2a9e3aeea614b878941e053/src/Speed/Indep/Src/Physics/HumanSteeringFeedback.cpp#L119-L130));
  - a **surface effect** from the surface ids at car+0x394/+0x398 (kinds 8-11 and 15-17 mapped to level and parameter);
  - a **rumble** when either id is 13 and speed is above 23 m/s ([L131-161](https://github.com/troikoss/nfsu2-re/blob/1087484d3a96cfa9a2a9e3aeea614b878941e053/src/Speed/Indep/Src/Physics/HumanSteeringFeedback.cpp#L131-L161)). UNVERIFIED what surface 13 is (rumble strip or kerb are likely).
- **Caller.** `HumanSteering::Update` at `0x41dfc0` calls it unconditionally after picking keyboard, analog or alternate steering ([HumanSteeringUpdate.cpp L275-288](https://github.com/troikoss/nfsu2-re/blob/1087484d3a96cfa9a2a9e3aeea614b878941e053/src/Speed/Indep/Src/Physics/HumanSteeringUpdate.cpp#L275-L288)). `HumanSteering` is the +0x220 subobject of the human input, with `car0` at +0 ([HumanSteering.h L7-31](https://github.com/troikoss/nfsu2-re/blob/1087484d3a96cfa9a2a9e3aeea614b878941e053/src/Speed/Indep/Src/Physics/HumanSteering.h#L7-L31)). The per-frame human update `0x41e2c0` calls `0x41dfc0` ([pc-human-steering.md L145-160](https://github.com/troikoss/nfsu2-re/blob/1087484d3a96cfa9a2a9e3aeea614b878941e053/docs/pc-human-steering.md#L145-L160)).
- **Presence flag and menu option.** Force-feedback presence is the query `0x5B8240`, which reads `0x87078C` ([pc-collision-notifications.md L17](https://github.com/troikoss/nfsu2-re/blob/1087484d3a96cfa9a2a9e3aeea614b878941e053/docs/pc-collision-notifications.md#L17)). The pause menu has strings `MU_PAUSE_VIBRATION_PC` "Feedback:" and `MU_PAUSE_VIBRATION_GC` "Rumble Feature:" ([yugecin language dump L2361-2365](https://github.com/yugecin/nfsu2-re/blob/192090c564159b6a25e8dda06a8701477f7b5f1b/docs/dumps/language_english.txt#L2361-L2365)). UNVERIFIED whether the PC option is hidden unless `0x87078C` is set, and whether it can serve as an in-game rumble toggle.
- **Collision events.** Contact events `0x5A9430`/`0x5A9570` call the audio collision wrappers `0x483E20` (register) and `0x483E40` (unregister) on `*0x82B884`. Car-to-car contacts also post a game message via `0x5E0360` ([pc-collision-notifications.md L8-16](https://github.com/troikoss/nfsu2-re/blob/1087484d3a96cfa9a2a9e3aeea614b878941e053/docs/pc-collision-notifications.md#L8-L16)). Their arguments are not documented, so they need RE before use as impact sources. Reversed in ticket 13 (`docs/research/collision-events.md`): the force arrives in `CollisionEvent::Accumulate 0x5a9620`, which still holds the GC impact-rumble trigger.
- **Console rumble reference.** The GameCube USA disc (`GUGE69`) carries `Speed.elf`, "an unstripped build of the game with symbols" ([cobanov getting-started.md L15-21](https://github.com/cobanov/nfsu2-decomp/blob/8415642c08e580cda24b19102b95e33ce2448fcf/docs/getting-started.md#L15-L21)). It would be the UG2 counterpart of the PS2 MW reference used for ADR 0001 (`D:\Projects\NFS-XtendedInput\docs\adr\0001-console-inspired-not-console-accurate-rumble.md`). UNVERIFIED: whether its rumble code is a console `IFeedback`-like class. It needs a disc dump.

### 3.4 Telemetry candidates on the UG2 car object (`MoverModeOwner`, troikoss names)

UNVERIFIED as live values for every row: troikoss recovered these offsets for physics and HUD code, but nobody has observed them while driving with a rumble use in mind.

| Data | Location | Source |
|---|---|---|
| Player car pointer | `HumanSteering::car0` (`this+0` inside `0x406460`); also players table `0x8900AC` (2 entries) | [HumanSteering.h L9-10](https://github.com/troikoss/nfsu2-re/blob/1087484d3a96cfa9a2a9e3aeea614b878941e053/src/Speed/Indep/Src/Physics/HumanSteering.h#L9-L10), [PauseMenu.h L88-96](https://github.com/troikoss/nfsu2-re/blob/1087484d3a96cfa9a2a9e3aeea614b878941e053/src/Speed/Indep/Src/Frontend/PauseMenu.h#L88-L96) |
| Human-car test | `car+0x28 == 1` (`moverType28`) | [HumanSteeringFeedback.cpp L56](https://github.com/troikoss/nfsu2-re/blob/1087484d3a96cfa9a2a9e3aeea614b878941e053/src/Speed/Indep/Src/Physics/HumanSteeringFeedback.cpp#L56) |
| Velocity vector (m/s) | `car->State()` = car+0x40 (`DrivetrainAuxiliary`), `velocity30` → car+0x70; `GetVelocity 0x4018A0` | [VehicleMover.h L500-510](https://github.com/troikoss/nfsu2-re/blob/1087484d3a96cfa9a2a9e3aeea614b878941e053/src/Speed/Indep/Src/Physics/VehicleMover.h#L500-L510), [Drivetrain.h L175-184](https://github.com/troikoss/nfsu2-re/blob/1087484d3a96cfa9a2a9e3aeea614b878941e053/src/Speed/Indep/Src/Physics/Drivetrain.h#L175-L184) |
| Speed scalar | `car+0x42C` (`speed42C`, used for steering rate) | [VehicleMover.h L441-470](https://github.com/troikoss/nfsu2-re/blob/1087484d3a96cfa9a2a9e3aeea614b878941e053/src/Speed/Indep/Src/Physics/VehicleMover.h#L441-L470), [HumanSteeringUpdate.cpp L258](https://github.com/troikoss/nfsu2-re/blob/1087484d3a96cfa9a2a9e3aeea614b878941e053/src/Speed/Indep/Src/Physics/HumanSteeringUpdate.cpp#L258) |
| Gear | `car+0x434` (`gear434`; same byte as `DrivetrainAuxiliary::gear3F4` at +0x40) | [VehicleMover.h L469](https://github.com/troikoss/nfsu2-re/blob/1087484d3a96cfa9a2a9e3aeea614b878941e053/src/Speed/Indep/Src/Physics/VehicleMover.h#L469), [Drivetrain.h L220](https://github.com/troikoss/nfsu2-re/blob/1087484d3a96cfa9a2a9e3aeea614b878941e053/src/Speed/Indep/Src/Physics/Drivetrain.h#L220) |
| Pending shift | `HasPendingShift 0x5ECD70` | [VehicleMover.h L503](https://github.com/troikoss/nfsu2-re/blob/1087484d3a96cfa9a2a9e3aeea614b878941e053/src/Speed/Indep/Src/Physics/VehicleMover.h#L503) |
| RPM | `*(car+0x968)` +0x58 (`CarReplayState::rpm58`, read by the HUD gauge `0x4C68D0`) | [VehicleMover.h L434-438](https://github.com/troikoss/nfsu2-re/blob/1087484d3a96cfa9a2a9e3aeea614b878941e053/src/Speed/Indep/Src/Physics/VehicleMover.h#L434-L438) |
| Throttle | `car->input30` +0x20C | [VehicleMover.h L288](https://github.com/troikoss/nfsu2-re/blob/1087484d3a96cfa9a2a9e3aeea614b878941e053/src/Speed/Indep/Src/Physics/VehicleMover.h#L288) |
| Wheel load ×4 | `car+0x370` floats | [HumanSteeringFeedback.cpp L119-120](https://github.com/troikoss/nfsu2-re/blob/1087484d3a96cfa9a2a9e3aeea614b878941e053/src/Speed/Indep/Src/Physics/HumanSteeringFeedback.cpp#L119-L120) |
| Surface ids (two wheels or axles) | `car+0x394`, `car+0x398`; flags `+0x390/+0x391` | [HumanSteeringFeedback.cpp L99-132](https://github.com/troikoss/nfsu2-re/blob/1087484d3a96cfa9a2a9e3aeea614b878941e053/src/Speed/Indep/Src/Physics/HumanSteeringFeedback.cpp#L99-L132) |
| Slip | `DrivetrainAuxiliary` `slip3DC`/`slip3E0`, `GetSteeringSlip 0x59FA10` | [Drivetrain.h L210-245](https://github.com/troikoss/nfsu2-re/blob/1087484d3a96cfa9a2a9e3aeea614b878941e053/src/Speed/Indep/Src/Physics/Drivetrain.h#L210-L245) |
| Nitrous | stage from remaining fraction `0x59FA30`; HUD `NitrousUpdate 0x4C7B20` | [NitrousState.cpp L66](https://github.com/troikoss/nfsu2-re/blob/1087484d3a96cfa9a2a9e3aeea614b878941e053/src/Speed/Indep/Src/Physics/NitrousState.cpp#L66), [pc-hud-freeroam.md L129](https://github.com/troikoss/nfsu2-re/blob/1087484d3a96cfa9a2a9e3aeea614b878941e053/docs/pc-hud-freeroam.md#L129) |
| Physics clock | `drivetrainClock × drivetrainClockScale` (used for jolt timing) | [HumanSteeringFeedback.cpp L109](https://github.com/troikoss/nfsu2-re/blob/1087484d3a96cfa9a2a9e3aeea614b878941e053/src/Speed/Indep/Src/Physics/HumanSteeringFeedback.cpp#L109) |
| In-race gate | `*0x8900D8 == 4` (troikoss) vs NFSU-XI's `*0x8654A4 == 3` | [HumanSteeringFeedback.cpp L58](https://github.com/troikoss/nfsu2-re/blob/1087484d3a96cfa9a2a9e3aeea614b878941e053/src/Speed/Indep/Src/Physics/HumanSteeringFeedback.cpp#L58), [NFSU-XI dllmain L1980](https://github.com/xan1242/NFSU-XtendedInput/blob/0b88532a99a06334e2385a5f251ea502dd9d7555/dllmain.cpp#L1980). These are two different globals; work out which one means "driving, not paused". |

Other community sources checked, with no input or feedback addresses:
- ExOpts ([ExtraOptionsStuff.h](https://github.com/ExOptsTeam/NFSU2ExOpts/blob/801539e248cea6a91769dce72e7f086753a29423/NFSU2ExtraOptions/ExtraOptionsStuff.h)) patches race-option code only.
- Unlimiter ([nlgxzef/NFSU2Unlimiter@3eb8beb](https://github.com/nlgxzef/NFSU2Unlimiter/tree/3eb8beb6cc17fa941e170a25ad756c614bbf9308)) has none.
- yugecin has a hooks project, a Cheat Engine table and string dumps, but no FFB.

---

## 4. Existing UG2 FFB and rumble work

### 4.1 NFSU2 Wheel Fix (Nexus mod 115)

- **What it is.** Author "Mksnnn", version 1.0, created 2026-10-11 and updated 2026-10-12 ([Nexus v2 GraphQL `legacyModsByDomain` for needforspeedunderground2/115](https://api.nexusmods.com/v2/graphql), queried 2026-10-17). It installs `scripts\ffb.asi` plus `wheel_setup.exe`.
- **Features (from the mod page):**
  - "fixes ingame FFB for modern hardware";
  - a "Modern implementation of ffb";
  - linear steering, H-shifter, sequential shifter, handbrake and clutch support;
  - multiple-device support;
  - testing on a T300 with T-LCM and TH8A, and "only with NFSU2 Widescreen Fix".
- **No source is linked.** A GitHub user `Mksnnn` (Mikołaj Bolek) exists, but has only two unrelated public repos ([api.github.com/users/Mksnnn](https://github.com/Mksnnn)). UNVERIFIED that it is the same person. Treat the mod as closed source.
- **It targets DirectInput wheels, not pad rumble.** It most likely patches or replaces the manager at `*0x870760` or `0x406460`. That is UNVERIFIED, but it matters for coexistence (§6, conflict risks).

### 4.2 Other searches

- GitHub repo searches for "NFSU2 rumble", "Underground 2 vibration", "NFSU2 force feedback", "NFSU2 FFB", "ffb.asi", "NFSU2 wheel fix" and "nfsu2 xinput" returned **0 results** (`gh search repos`, 2026-10-17). Code searches for `DoFFB` and `UpdateTireSkid` only hit MW projects ([dbalatoni13/nfsmw `IFeedBack.h`](https://github.com/dbalatoni13/nfsmw/blob/main/src/Speed/Indep/Src/Input/IFeedBack.h)).
- The UG2 RE and recompilation projects (troikoss/nfsu2-re, cobanov/nfsu2-decomp, codepdbh/nfsu2-recompiled, whoismept/OpenUG2) have no rumble implementation. troikoss stubs the FFB manager as native traps ([NativeVehicle.cpp L188-200](https://github.com/troikoss/nfsu2-re/blob/1087484d3a96cfa9a2a9e3aeea614b878941e053/src/Platform/Native/NativeVehicle.cpp#L188-L200)).
- **Known workaround:** XInput Plus with DirectInput output gives spotty vibration from the PC FFB path (AeroWidescreen in [NFS-XI #10, 2022-05-01](https://github.com/xan1242/NFS-XtendedInput/issues/10)). It conflicts with XtendedInput's DInput kill.

---

## 5. Approach comparison

### (A) Add a rumble module to a fork of NFSU-XtendedInput 2.7

**Pros**
- One ASI.
- The pad mapping is already known (P1→pad 0, P2→pad 1).
- It already owns the WndProc hook, ini and game-flow checks, so focus loss and pause handling fit naturally.

**Cons**
- The upstream repo is frozen and will be superseded by the rewrite.
- `dllmain.cpp` is a 2,098-line monolith.
- The project pins SDK `10.0.22000.0` and the `v140` toolset for its Win7 configs, and neither is installed (§7).
- Users would have to swap their XtendedInput binary for an unofficial one.

**Hooks to find:** the same game hooks as (C). Only the plumbing differs.

### (B) Add UG2 to the user's NFS-XtendedInput fork

**Pros**
- One codebase for MW and UG2 rumble.

**Cons**
- The NFS-XI base layer targets the newer `IOModule`/`InputDevice` factory (`INPUTDEVICE_FACTORY_INITIALIZER_ADDR` per game in [Definitions.h](https://github.com/shaneomac1337/NFS-XtendedInput/blob/b5aa64ca241c43ad2fbab316896f2ccf43efea96/src/Definitions.h#L116)). UG2 uses joystick events and ScannerConfigs. UG2 would need the whole NFSU-XI input layer ported first: FE hooks, steering handler, KB/mouse and every address in §3.2.
- That duplicates xan1242's unpublished rewrite.

**Effort:** highest. **Not recommended.**

### (C) Standalone rumble ASI next to XtendedInput 2.7 (recommended)

**Pros**
- Independent of whichever input mod is installed (XtendedInput 2.7, the future rewrite, or none).
- The user keeps the official XtendedInput binary.
- Small and focused, and it can share a rumble-core header with the MW fork.
- No `XInputSetState` conflict, because 2.7 never writes motors.

**Cons**
- It must choose the pad itself: default to the `device` argument of `0x406460` mapped P1→0 and P2→1, which matches 2.7's fixed mapping.
- It must detect focus loss without owning WndProc: poll `GetForegroundWindow()` against `*0x870990`, or subclass the window after XtendedInput has.
- It is a second ASI hooking game code, so it needs pattern or byte checks before patching, as the MW `RumbleInstallPatches` does.

**Hooks to find:** see §6.

### Reuse in all cases

The mixer, ducking and fatigue, envelopes, ramps and pulses, shift presets, trigger effects, the WGI backend, stop-all and watchdog (§2.4) carry over unchanged. Rewrite these for UG2:
- vehicle access;
- surface waves (UG2 has surface ids, not Attrib FFB wave records, so derive textures from the id table in §3.3 or tune by hand);
- collision strength (from speed delta and wheel load instead of `COLLISION_INFO`);
- NOS and shift detection (poll and edge-detect instead of vtable pushes).

---

## 6. UG2 addresses and hooks still to find or verify (Ghidra on `speed2.exe`)

1. **Tick hook.** `0x406460` (`__thiscall`, `HumanSteering*`, float input, int device): check its prologue bytes for a safe detour, and its call frequency (per frame or per physics substep). Check whether it runs during pause, replay, the countdown and FE car previews. Alternative: the human update `0x41e2c0`.
2. **Wheel FFB coexistence.** Call the original `0x406460` when a real FF wheel is present (`HasDevice 0x5BFD70` returns true). Find out how Wheel Fix's `ffb.asi` hooks, by watching its patches at runtime only if the user installs it.
3. **Collisions.** Find the arguments of contact events `0x5A9430`/`0x5A9570` and audio `0x483E20`, looking for impulse, closing speed, other-object type, and wall vs car vs prop. Fallback: the game's own speed-drop rule (above 4 m/s with a 0.15 s gap) from `0x406460`.
4. **NOS engaged flag** on the car or drivetrain. Leads are `0x59FA30`, HUD `0x4C7B20`, and `GetNitrousElapsed`/`Remaining` in `Drivetrain.h`.
5. **Brake and handbrake** fields on `MoverInput` (throttle is at +0x20C), for trigger effects and lockup.
6. **Per-wheel slip and skid.** Find the `DrivetrainWheel` array via `car->mover34->wheels38[i]` (as in [HumanSteeringFeedback.cpp L82-84](https://github.com/troikoss/nfsu2-re/blob/1087484d3a96cfa9a2a9e3aeea614b878941e053/src/Speed/Indep/Src/Physics/HumanSteeringFeedback.cpp#L82-L84)), plus its slip fields.
7. **Live RPM.** Confirm `*(car+0x968)+0x58` updates outside replays, or find the drivetrain RPM.
8. **Gear change edge.** Watch `car+0x434` and `HasPendingShift 0x5ECD70`, and check whether a missed-shift or perfect-shift signal exists (drag races).
9. **Surface id meanings.** Find the names for ids 8-17, especially 13 (rumble strip?), and whether +0x394/+0x398 are front and rear or left and right.
10. **Driving and paused gate.** Decide between `*0x8900D8 == 4`, `*0x8654A4 == 3` and the pause state.
11. **Player-to-pad mapping** for split screen: device slots `0x864788[device]` (`0x571A60` tests `!= 0xFF`).
12. **Optional:** the pause-menu "Feedback:" option and `0x87078C`, as an in-game toggle.

---

## 7. Build and tooling status on this PC (checked read-only)

### Visual Studio

- **Installed:** Visual Studio Build Tools 2026 (18.10.2) at `C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools`, from `vswhere -all -products *`.
- **MSVC toolsets:** 14.16, 14.29, 14.44 and 14.51, all with x86 libs and `Hostx64\x86\cl.exe`.
- **Platform toolsets:** `v141`, `v142`, `v143` and `v145`. **`v140` is missing.**
- **Windows SDK:** only `10.0.26100.0`. It includes `um\x86\xinput.lib`, `xinput9_1_0.lib`, `runtimeobject.lib` and `winrt\windows.gaming.input.h`.

### Repo build setups

- **The fork** is `src/NFS_XtendedInput.vcxproj`: Win32 DLL with `.asi` output, `v143` (Win7 configs `v142`), SDK `10.0`, C++14, and `injector` plus a `mINI` submodule ([.gitmodules](https://github.com/shaneomac1337/NFS-XtendedInput/blob/b5aa64ca241c43ad2fbab316896f2ccf43efea96/.gitmodules)). It already builds here: `D:\Projects\NFS-XtendedInput\src\Release-MW\NFS_XtendedInput.asi` exists.
- **NFSU-XI** is `NFSU_XtendedInput.vcxproj`: Win32, `v143` for the normal configs and `v140` for the Win7 ones, SDK pinned to `10.0.22000.0`, with bundled `includes\injector` and `IniReader.h` ([vcxproj L40-60](https://github.com/xan1242/NFSU-XtendedInput/blob/0b88532a99a06334e2385a5f251ea502dd9d7555/NFSU_XtendedInput.vcxproj#L40-L60)). To build it here, retarget with `/p:WindowsTargetPlatformVersion=10.0.26100.0` and skip the Win7 configs, or install the 22000 SDK and v140.
- **For (C):** clone the fork's `src/inc/injector` and mINI layout, use `v143`/SDK `10.0`, and no extra installs are needed.

### Reverse-engineering tools

- **Ghidra MCP** responds (`health_ping` → `pong`) and has no open programs. The existing projects are `D:\GhidraProjects\NFSMW` and `NFSMW_PS2`; there is no NFSU2 project yet.
- **Plan:** create `D:\GhidraProjects\NFSU2`. Import a copy of `speed2.exe` taken from the game folder (reading only) and auto-analyse it. Then apply troikoss's 818 `name = 0x…` entries from `OriginalSymbols.ld` ([file](https://github.com/troikoss/nfsu2-re/blob/1087484d3a96cfa9a2a9e3aeea614b878941e053/src/Platform/Native/OriginalSymbols.ld)), which is valid because the SHA matches. That mirrors how the MW project imported `dbalatoni13/nfsmw` symbols (`D:\Projects\NFS-XtendedInput\docs\research\mw-ifeedback-ghidra.md`).
- **REA** tools are listed in this session, but the user's MW notes record that "REA could not analyse this binary": its Windows Ghidra provider only accepts x86-64 PE (`mw-ifeedback-ghidra.md` line 7). Expect the same for 32-bit `speed2.exe`. Use Ghidra MCP, with Capstone as the second opinion as on MW.
- No analysis was run on `speed2.exe`. Only its SHA-256 was computed.

---

## 8. Proposed project layout and first milestones

### Layout

- **Use a new folder, `D:\Projects\nfsu2-rumble`, as its own git repo.** Keep it out of `nfsu2-modding`, which is a docs and install-log folder, not a git repo. Mirror the fork's layout:
  - `src/`: `NFSU2_Rumble.vcxproj`, `dllmain.cpp`, `UG2_Addresses.h`, `UG2_Telemetry.h`
  - `src/inc/`: `injector`, `mINI`, `RumbleCore.h`
  - `data/`: `NFSU2_Rumble.ini`
  - `docs/research`, `docs/adr` and `GLOSSARY.md`, as in `D:\Projects\NFS-XtendedInput`
- **Shared core.** Put `RumbleCore.h` (the game-agnostic part from §2.4) in the NFS-XtendedInput fork first, on a refactor branch, and copy it into nfsu2-rumble with an "upstream: fork@sha" header. Promote it to a submodule or a shared repo only if both games keep changing it.
- **Keep docs where they are.** Leave this research doc in `nfsu2-modding\docs\research`. UG2 RE notes (Ghidra findings) go in `nfsu2-rumble\docs\research\ug2-feedback-ghidra.md`.

### Branch and commit naming

The fork uses `feature/xinput-rumble` locally (`git branch` in `D:\Projects\NFS-XtendedInput`) and commit prefixes like `[MW] rumble: …` (see the commits in §2).

- In nfsu2-rumble: `main`, plus `feature/ug2-rumble-telemetry`, `feature/ug2-rumble-effects` and `feature/ug2-impulse-triggers`. Commit prefix `[UG2] rumble: …`.
- In the NFS-XtendedInput fork: `refactor/rumble-core`, with prefix `[core] rumble: …`. If (A) is ever chosen, fork NFSU-XtendedInput and use `feature/ug2-rumble`.

### Milestones

- **M0, RE setup (Ghidra):** NFSU2 project, troikoss names imported, and `0x406460`, `0x41dfc0` and `0x41e2c0` checked (prologue, callers, frequency). Write up items 1, 3, 4 and 10 from §6.
- **M1, telemetry ASI with no output:** detour `0x406460`, chaining to the original. Log speed, gear, RPM, surfaces, load, throttle, the speed-drop events and `device` to `scripts\NFSU2_Rumble.log`, the same format idea as MW `Telemetry=1`. Test next to XtendedInput 2.7 and WSF.
- **M2, motors:** port `RumbleCore`. Impacts from speed-drop and collision events, bumps and landings from load spikes, surface textures from ids, a gear-shift knock, plus pause, focus, watchdog and DLL-detach stops.
- **M3:** NOS, tyre slip and lockup, impulse triggers (WGI auto mode), and an ini mirroring the MW `[Rumble]` keys ([MW ini L22-36](https://github.com/shaneomac1337/NFS-XtendedInput/blob/b5aa64ca241c43ad2fbab316896f2ccf43efea96/data/Config-MW/NFS_XtendedInput.ini#L22-L36)).
- **M4:** split-screen P2, an optional in-game Feedback toggle, a release pack, and a decision on whether to offer it upstream once the rewrite appears.

---

## 9. Open questions for the user

1. Do you use or plan to use a FF wheel or the NFSU2 Wheel Fix? If so, the ASI must chain to the original `0x406460` and avoid fighting `ffb.asi`.
2. Is a separate `NFSU2_Rumble.asi` acceptable, or do you want a single XtendedInput replacement (approach A)?
3. Should split-screen P2 get rumble on pad 1?
4. Do you have, or want to dump, the GameCube USA disc for `Speed.elf` symbols, as a console rumble reference like the PS2 MW one?
5. OK to name troikoss/nfsu2-re as the source of the addresses in the code and README? Its MIT license covers only its original contributions ([LICENSE](https://github.com/troikoss/nfsu2-re/blob/1087484d3a96cfa9a2a9e3aeea614b878941e053/LICENSE)).
6. Should the rumble-core refactor land in the MW fork now, which touches released code, or should UG2 start from a copy and be merged later?
7. Publish as a new GitHub repo under shaneomac1337 when ready (not done in this research)?

## 10. Decisions (2026-10-17)
- Approach C: a standalone `NFSU2_Rumble.asi` next to the stock XtendedInput 2.7.
- Shared rumble code: copy the game-agnostic parts from the MW fork now, and merge back into a common core later. The released MW fork is not touched for now.
- Project: a new git repo at `D:\Projects\nfsu2-rumble`.
- Credit troikoss/nfsu2-re (MIT) for the UG2 addresses in code comments and the README.
- Pad only: no FF wheel is connected (hardware scan, 2026-10-17), so there's no need to fight `ffb.asi`, but still chain to the original `0x406460`.
