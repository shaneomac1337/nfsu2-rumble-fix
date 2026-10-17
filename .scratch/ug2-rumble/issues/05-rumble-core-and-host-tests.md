# 05: Rumble core plus host test exe

**What to build:** The game-agnostic rumble core copied from the MW fork, reshaped to take a car snapshot plus detected events plus time and return motor and trigger levels. A host-side test exe proves it works without the game.

**Blocked by:** None (can start immediately).

**Status:** ready-for-agent

- [ ] The core contains the mixer, ducking, fatigue fade, envelopes, ramps, pulses, shift presets, trigger effects, the XInput output (1 % rounding, send only on change), the WGI trigger backend with auto mode, stop-all and the watchdog
- [ ] It has no MW-specific code (no `IFeedback` vtable, no MW addresses, no Attrib surfaces) and no dependency on XtendedInput's globals
- [ ] A header comment names the MW fork commit it was copied from
- [ ] A doctest test exe in the same solution builds and runs on the host
- [ ] Tests use only the core's public interface: a scripted snapshot sequence gives the expected motor levels, the settings scale them, and the defaults equal the MW shipped defaults
- [ ] The core builds into both the ASI and the test exe
