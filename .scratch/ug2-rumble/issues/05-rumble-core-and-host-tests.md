# 05: Rumble core plus host test exe

**What to build:** The game-agnostic rumble core copied from the MW fork, reshaped to take a car snapshot plus detected events plus time and return motor and trigger levels. A host-side test exe proves it works without the game.

**Blocked by:** None (can start immediately).

**Status:** resolved

- [x] The core contains the mixer, ducking, fatigue fade, envelopes, ramps, pulses, shift presets, trigger effects, the XInput output (1 % rounding, send only on change), the WGI trigger backend with auto mode, stop-all and the watchdog
- [x] It has no MW-specific code (no `IFeedback` vtable, no MW addresses, no Attrib surfaces) and no dependency on XtendedInput's globals
- [x] A header comment names the MW fork commit it was copied from
- [x] A doctest test exe in the same solution builds and runs on the host
- [x] Tests use only the core's public interface: a scripted snapshot sequence gives the expected motor levels, the settings scale them, and the defaults equal the MW shipped defaults
- [x] The core builds into both the ASI and the test exe (test exe: yes; ASI: since ticket 03, see Comments)

## Comments

- Layout: `src/inc/RumbleCore.h` (header-only, no Windows headers) holds the effects (`RumbleEffects`), the output logic (`RumbleDevice`: 1 % rounding, send on change, pad switch, trigger-path switch, watchdog), `RumbleStopAllPads` and the auto-mode rule (`RumbleUseTriggerPads`). XInput and Windows.Gaming.Input sit behind `RumbleBackend`; the real one is `src/inc/RumbleWin.h` (`RumbleWinBackend`, `RumbleGetTime`), which only the ASI includes. Tests: `tests/` (doctest 2.4.11 vendored as `tests/doctest.h`), solution `src/NFSU2_Rumble.sln`.
- ASI linkage stays with ticket 03: no ASI project existed when this landed. Ticket 03 adds `NFSU2_Rumble.vcxproj` to `src/NFSU2_Rumble.sln`, puts `src\inc` on its include path, includes `RumbleWin.h` and links `xinput.lib` (or `XInput9_1_0.lib`). `RumbleWin.h` was checked to compile and link with v143 / SDK 10.0.26100 / C++14 from a scratch translation unit.
- Not built here, as the ticket asks (later tickets): the UG2 detectors (impacts, bumps, gear, NOS, tyres, surfaces, shift-timing cue), the baseline and engine textures, the surface-id wave table, the pad ini key, the telemetry logger. The snapshot (`RumbleCarSnapshot`), events (`RumbleEvents`), game state (`RumbleGameState`) and surface table (`RumbleEffects::SetSurfaceTable`) are the plug-in points.
- Countdown currently mutes Impacts, Surface and Tyres and keeps Car effects; engine and baseline arrive with tickets 07/08.
- Deviations from the MW fork, listed in the header comment: events start their pulses before the tick's sample (MW advanced collisions one dt first), trigger levels are mixed every tick even on XInput (the output drops them), and the MW-only blown tyre, engine blown and collision formulas are gone (detectors pass 0-1 strengths).
- Ticket 03: the ASI (`src/NFSU2_Rumble/NFSU2_Rumble.vcxproj`, in `src/NFSU2_Rumble.sln`) has `src\inc` on its include path, includes `RumbleWin.h` (and so `RumbleCore.h`) from `dllmain.cpp`, links `xinput.lib`, and builds in Debug and Release. It holds one `RumbleWinBackend` and calls `RumbleStopAllPads(backend, settings, true)` on DLL detach when hooked. Box ticked.

- 2026-10-17 (implement-spec): Code complete and merged to `feature/ug2-rumble` (bba6cea). All acceptance criteria met.
