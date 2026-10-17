# 02: GameCube rumble system reversed

**What to build:** A research note describing how the GameCube build of UG2 decides when to rumble and what each rumble feels like, mapped to the PC signals that could drive the same moments (ADR 0002).

**Blocked by:** None (can start immediately).

**Status:** ready-for-agent

- [ ] The GC small-data bases (r13, r2) are set in the `NFSU2_GC` project so that globals decompile by name
- [ ] Every rumble type is listed with its name (from `RumbleDebugNames`), its settings (`RumbleSettings`) and its envelope (the `*RumbleEnvelope` / `*RumblePoints` tables decoded to time and level)
- [ ] Every call site of `TriggerPortRumble`, `PortRumble`, `SetRumble` and `Car::MaybeRumble` is listed with the game condition that triggers it and its strength argument
- [ ] `bRumbleEnabled`, `CanRumble`, `RumbleShutoffTime` and the start/stop ranges explained: how rumble is gated and stopped
- [ ] Each GC trigger mapped to a candidate PC signal or car-snapshot field, marked confirmed or unconfirmed
- [ ] A note on whether the GC DWARF data gives a usable `Car` layout that matches the PC offsets
