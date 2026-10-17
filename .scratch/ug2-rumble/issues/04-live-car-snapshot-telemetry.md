# 04: Live car snapshot telemetry

**What to build:** With `Telemetry = 1`, the mod logs a car snapshot and the detected game state every tick, so the offsets from the research are confirmed against real driving before any effect uses them.

**Blocked by:** 03.

**Status:** ready-for-agent

- [ ] Each tick logs: time, game state (driving, paused, replay, countdown, menus/FE), device, speed, velocity, gear, pending shift, RPM, throttle, the four wheel loads, the surface ids and their flags
- [ ] Game memory reads are fault-protected: a bad pointer skips the snapshot instead of crashing
- [ ] The log stays usable: one line per tick, a header with the column names, flushed regularly
- [ ] A test drive confirms each field changes as expected (accelerate, shift, brake, hit a wall, jump, kerb, grass), and each field is marked confirmed or wrong in the research note
- [ ] The game-state detection matches the spec's rules when paused, in a replay, in the countdown and in the garage
- [ ] Surface ids seen on known surfaces are recorded, to resolve their meanings (especially 13)
