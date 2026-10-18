# Spec: controller rumble for NFSU2 PC (M0–M3)

Status: ready-for-agent

Source research: `docs/research/nfsu2-rumble.md`. Tooling: `docs/tooling.md`. Decisions: `docs/adr/0001-ini-is-the-only-rumble-switch.md`, `docs/adr/0002-console-inspired-not-console-accurate-rumble.md`. Vocabulary: `GLOSSARY.md`.

## Problem Statement

Need for Speed: Underground 2 on PC never vibrates an XInput pad. Its only feedback path drives DirectInput force-feedback wheels, and with XtendedInput 2.7 installed (the usual way to get pad support) DirectInput never even finds a device, so that path is dead. A player on an Xbox pad drives the whole game without feeling a crash, a kerb, a landing, NOS or a gear change. The MW fork of XtendedInput already has a full rumble implementation, but nothing like it exists for UG2, and UG2's input architecture is different enough that the MW approach (implementing the game's console feedback interface) does not carry over.

## Solution

A standalone `NFSU2_Rumble.asi` that runs next to the stock XtendedInput 2.7 and Widescreen Fix. Each tick it reads a **car snapshot** of the player's car, infers **detected events** (impacts, bumps, landings, shifts, NOS engaging) from changes between snapshots, and plays **rumble effects** on the player's pad through the same mixer, envelopes and trigger code the MW fork uses. The player turns it on, off and tunes it only through `NFSU2_Rumble.ini`, with the same `[Rumble]` keys and defaults as MW. The GameCube build's rumble system serves as the reference for which moments rumble and how each pulse is shaped; strengths and the extra effects come from the MW design.

## User Stories

1. As a pad player, I want my controller to rumble when I crash into a wall, so that impacts feel physical.
2. As a pad player, I want a car-to-car hit to rumble in proportion to how hard it was, so that a tap and a T-bone feel different.
3. As a pad player, I want a light scrape along a barrier to feel like a scrape and not a crash, so that I can tell grinding from hitting.
4. As a pad player, I want to feel kerbs and rumble strips as a quick run of hits, so that I know I am on the edge of the track.
5. As a pad player, I want to feel bumps and landings after jumps, so that the road surface reads through the pad.
6. As a pad player, I want off-road surfaces (grass, dirt, gravel) to feel rougher than tarmac, so that I notice leaving the road.
7. As a pad player, I want a faint road baseline while driving, so that the pad feels alive without masking events.
8. As a pad player, I want the baseline never to be louder than any event, so that important cues are never drowned out.
9. As a pad player, I want to feel wheelspin when I launch too hard, so that I can manage throttle.
10. As a pad player, I want to feel lockup when I brake too hard, so that I can manage braking.
11. As a pad player, I want to feel a slide or drift building, so that I know when the car is at its limit.
12. As a pad player, I want a short kick when NOS engages and a faint sustain while it burns, so that I feel the boost without numb hands.
13. As a pad player, I want a short knock on each gear change, so that shifts feel mechanical.
14. As a drag racer, I want a short cue on a Perfect or Missed shift and nothing else, so that shift timing has feedback without noise.
15. As a pad player, I want engine texture that follows RPM faintly, so that the car feels like it has an engine.
16. As a pad player, I want impacts to briefly duck the textures, so that a crash reads clearly.
17. As a pad player, I want long-running textures to fade slowly, so that long stretches of rough road don't numb my hands.
18. As an Xbox One or Series pad owner, I want trigger rumble on LT for brake slip and on RT for throttle slip and shifts, so that the triggers tell me about grip.
19. As a player with more than one controller or a Steam virtual pad, I want trigger rumble to switch itself off in auto mode, so that it never goes to the wrong device.
20. As a player, I want rumble to stop the moment I pause, so that the pad doesn't buzz on the pause menu.
21. As a player, I want no rumble in menus, the garage or the car preview, so that only driving vibrates.
22. As a player, I want no rumble during replays, so that only live driving vibrates.
23. As a player, I want only engine and baseline during the pre-race countdown, so that revving feels alive before the start.
24. As a player in free roam, I want the same rumble as in races, so that the whole game feels consistent.
25. As a player, I want rumble to stop when I alt-tab or the game loses focus, so that the pad doesn't vibrate on my desktop.
26. As a player, I want the motors to stop when the game closes or crashes out of the mod, so that the pad never keeps vibrating.
27. As a player, I want a watchdog to stop the motors if the game stops ticking, so that a hang never leaves the pad buzzing.
28. As a player, I want one ini switch that turns all rumble off, so that I can disable it without uninstalling.
29. As a player, I want an overall intensity setting from 0 to 2, so that I can match my pad and taste.
30. As a player, I want separate strengths for Impacts, Surface, Tyres and Car, so that I can turn down the effects I dislike.
31. As a player, I want left and right motor scales and a motor swap, so that unusual pads feel right.
32. As a player, I want a gear-shift knock setting from off to max, so that I can tune or remove shift feedback.
33. As a player, I want trigger rumble off, always or auto, with its own intensity and optional pedal scaling, so that I can tune the triggers.
34. As a player, I want the same ini keys and defaults as the MW mod, so that both games configure and feel alike.
35. As a player, I want the rumble to go to pad 0 by default, matching XtendedInput 2.7, so that it works out of the box.
36. As a player with an unusual setup, I want an ini key to pick pad 0–3 or the last active pad, so that rumble reaches the pad I hold.
37. As a player, I want the game's own "Feedback" option to have no effect on the mod, so that there is exactly one switch.
38. As a player running a different exe or another mod that patches the same code, I want the mod to disable itself and log why, so that the game still runs normally.
39. As a player, I want no message boxes from the mod, so that startup is never interrupted.
40. As a player without XtendedInput, I want the mod to work on a best-effort basis, so that it isn't tied to one input mod.
41. As a player using Widescreen Fix, I want both mods to work together, so that I don't have to choose.
42. As a tuner, I want an ini switch that logs every car snapshot and detected event to a file, so that I can tune effects from real data.
43. As a developer, I want the effect logic to run in a host-side test exe from scripted car snapshots, so that I can test it without the game.
44. As a developer, I want the shared rumble core to state which MW fork commit it was copied from, so that it can be merged back later.
45. As a developer, I want every UG2 address to credit troikoss/nfsu2-re in code comments and the README, so that its MIT license is respected.
46. As a developer, I want the RE findings for each signal written up before code depends on them, so that addresses are traceable.
47. As a developer, I want the GameCube rumble triggers and envelopes reversed and written up, so that UG2 effects follow the console's moments and shapes.
48. As a developer, I want each deviation from the GameCube behaviour recorded, so that later readers know it was deliberate.
49. As a developer, I want any effect whose signal can't be found reliably to be left out rather than faked, so that every shipped effect is trustworthy.
50. As a developer, I want impacts to work from the speed-drop rule first and switch to collision-event data if RE recovers it, so that impacts ship without waiting on the hardest RE.

## Implementation Decisions

### Architecture

- Approach C from the research: a standalone ASI, independent of whichever input mod is installed. It never owns WndProc and never writes pad input.
- The tick and the car source come from a detour on `HumanSteering::UpdateForceFeedback` (`0x406460`). The detour reads the car before the original's early returns: the original bails out when no FF device is present, which is always the case under XtendedInput. It always calls the original afterwards, so a real FF wheel would keep working.
- The detour is installed only after checking the expected prologue bytes. On a mismatch (unknown exe, another mod already hooked it) the mod installs nothing, writes one log line explaining why, and the game runs normally. No message box.

### Modules

- **Rumble core** (game-agnostic): the mixer, ducking, fatigue fade, envelopes, ramps, pulses, shift presets, trigger effects, the XInput output (1 % rounding, send only on change), the Windows.Gaming.Input trigger backend with auto mode, stop-all and the watchdog. Copied from the MW fork's rumble header with the effect logic lifted out of the MW `IFeedback` class. Its interface takes a car snapshot, the detected events and the time, and returns motor and trigger levels. A header comment records the source fork commit.
- **UG2 game layer**: addresses (credited to troikoss), the detour and byte check, reading the car snapshot from game memory with fault protection, game-state detection (driving, paused, replay, countdown, menus), pad selection, focus detection by polling the foreground window against the game window, and the DLL-detach stop.
- **UG2 event detectors** (pure, no game memory): turn a sequence of car snapshots into detected events. Impacts from the speed-drop rule (a drop above 4 m/s, 0.15 s minimum gap), refined or replaced by collision-event data if M0 recovers it. Bumps and landings from wheel-load spikes. Gear shifts from the gear field changing. NOS engage from the NOS state's rising edge. The drag shift-timing cue from a Perfect/Missed signal, if one is found. Surface textures from the surface ids.
- **Config**: `NFSU2_Rumble.ini`, `[Rumble]` section with the MW keys and defaults (Enabled 1, Intensity 1.0, motor scales 1.0, SwapMotors 0, Impacts/Surface/Tyres/Car 1.0, GearShift 2, ImpulseTriggers 2 = auto, TriggerIntensity 1.0, TriggerPedalScaling 1, Telemetry 0), plus a pad key (default pad 0 for P1; 0–3 or last active).
- **Telemetry logger**: when enabled, writes car snapshots and detected events to a log next to the ASI.

### Car snapshot contents

Speed, velocity, gear, pending shift, RPM, throttle, brake and handbrake, four wheel loads, surface ids, per-wheel slip and skid, NOS state, human-car flag, and game state. Starting offsets are in research §3.4. Each field is confirmed live in M0/M1 before an effect depends on it.

### Effects

- The same four rumble categories (Impacts, Surface, Tyres, Car) and effect names as MW, plus the drag shift-timing cue. No drift-specific effect: slide covers it.
- An effect ships only if its signal is confirmed reliable; otherwise it is left out and noted.
- GameCube `Speed.elf` (with symbols) is the reference for which moments rumble and each pulse's shape (ADR 0002). Strengths come from the MW design, because the GC motor is on/off only.

### Game-state rules

- Paused: stop.
- Replay: off.
- Pre-race countdown: engine and baseline only.
- Menus, garage, FE car preview: off.
- Free roam: on.
- Focus lost: stop.
- Game closing or DLL detach: stop.
- Watchdog: stop if ticks cease.

### Switch

The ini is the only switch (ADR 0001). The game's pause-menu Feedback option is ignored.

### Supported setups

- Required and tested: stock XtendedInput 2.7 plus Widescreen Fix on PC v1.2 US `speed2.exe` (SHA-256 in `docs/tooling.md`).
- Best effort: no XtendedInput.
- Out of scope: the future XtendedInput rewrite.

### Milestones

- **M0, RE:**
  - A persistent Ghidra project for `speed2.exe` with troikoss's symbols imported.
  - `0x406460`, `0x41dfc0` and `0x41e2c0` checked: prologue, callers, and call frequency including pause, replay, countdown and FE.
  - The driving/paused gate decided.
  - The NOS flag, brake/handbrake, per-wheel slip and live RPM found.
  - The collision-event arguments attempted.
  - The GameCube rumble system reversed (triggers, rumble types, envelopes), and each GC trigger mapped to its PC signal.
  - Findings written up under `docs/research/`.
- **M1, telemetry only:** the detour plus the snapshot reader plus the logger, with no output. Verified in game next to XtendedInput 2.7 and Widescreen Fix.
- **M2, motors:** the rumble core ported, impacts, bumps and landings, surface textures, gear knock, and every stop case.
- **M3, the rest:** NOS, tyre slip, lockup and slide, trigger rumble with auto mode, the drag shift-timing cue, and the full ini.

## Testing Decisions

- A good test drives a module only through its public interface and checks observable output. It never pins internal state or constants that tuning will change.
- **Core seam (automated, doctest):** a host-side test exe in the same solution feeds scripted car-snapshot sequences with timestamps, plus settings, into the event detectors and the rumble core, and asserts on motor and trigger levels per tick.
  - It covers: impact on a speed drop and respect for the minimum gap; bump on a load spike; shift knock on a gear edge; NOS kick on a rising edge; the shift-timing cue only on Perfect/Miss; ducking during impacts; fatigue fade over long textures; silence when paused, in replay and in menus; engine and baseline only in the countdown; category and intensity scaling; motor swap; pad selection; auto trigger mode falling back with more than one pad; and defaults matching the MW values.
  - No game memory, no XInput.
- **Game seam (manual):** the telemetry log plus play-testing with XtendedInput 2.7 and Widescreen Fix.
  - It covers: address reads, the detour and byte check (including a deliberately mismatched exe or a pre-hooked function to see the disable-and-log path), XInput and trigger output, focus loss, alt-tab, pause and replay.
- **Prior art:** none in tests; the MW fork has no automated tests. Its telemetry logger (`Telemetry=1`) is the prior art for the manual seam.

## Out of Scope

- Split-screen P2 rumble on pad 1.
- An in-game Feedback toggle.
- The release pack and publishing the repo.
- Offering it upstream to XtendedInput or its rewrite.
- Supporting the future XtendedInput rewrite.
- Force-feedback wheels and coexistence with NFSU2 Wheel Fix (`ffb.asi`), beyond always calling the original `0x406460`.
- Changes to the released MW fork; the shared core is copied now and merged back later.
- A dedicated drift texture.
- PS2 reference RE.

## Further Notes

- Tooling: Windows Ghidra 12.1.4 via MCP is the main workbench, with GameCubeLoader for Gekko. REA in WSL is the second opinion. x32dbg and Frida in `.tools/` are for live observation before M1 exists. Dolphin portable is for the GC image.
- GameCube `Speed.elf` (`GUGE69`, 22,210 symbols, old-style DWARF sections) is extracted to `D:\GhidraProjects\NFSU2_GC_src` and imported into the `NFSU2_GC` project. Starting points:
  - `TriggerPortRumble`, `PortRumble`, `UpdatePortRumblers`;
  - `tRumbler::StartRumble`, `Update` and `GetEnvelopeValue`;
  - `Car::MaybeRumble`, `CanRumble`, `SetRumble`;
  - the `*RumbleEnvelope` and `*RumblePoints` tables, `RumbleDebugNames`, `RumbleSettings`, `bRumbleEnabled`;
  - `PlayerSteering::ApplyForceFeedback`.
- The GC DWARF data may give `Car` struct layouts that help confirm PC offsets; the compilers differ, so treat it as a hint.
- Branches: `feature/ug2-rumble-telemetry`, `feature/ug2-rumble-effects`, `feature/ug2-impulse-triggers`. Commit prefix `[UG2] rumble: …`.

## Comments

- 2026-10-17 (implement-spec): All 14 tickets implemented on `feature/ug2-rumble` and code-reviewed. 05 and 14 resolved; the rest are `ready-for-human` pending in-game verification. Commit history and branch names deviate from Further Notes (single integration branch `feature/ug2-rumble`; some merge commits lack the `[UG2] rumble:` prefix).
