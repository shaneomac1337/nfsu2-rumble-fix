# 02: GameCube rumble system reversed

**What to build:** A research note describing how the GameCube build of UG2 decides when to rumble and what each rumble feels like, mapped to the PC signals that could drive the same moments (ADR 0002).

**Blocked by:** None (can start immediately).

**Status:** ready-for-human

- [ ] The GC small-data bases (r13, r2) are set in the `NFSU2_GC` project so that globals decompile by name
- [x] Every rumble type is listed with its name (from `RumbleDebugNames`), its settings (`RumbleSettings`) and its envelope (the `*RumbleEnvelope` / `*RumblePoints` tables decoded to time and level)
- [x] Every call site of `TriggerPortRumble`, `PortRumble`, `SetRumble` and `Car::MaybeRumble` is listed with the game condition that triggers it and its strength argument
- [x] `bRumbleEnabled`, `CanRumble`, `RumbleShutoffTime` and the start/stop ranges explained: how rumble is gated and stopped
- [x] Each GC trigger mapped to a candidate PC signal or car-snapshot field, marked confirmed or unconfirmed
- [x] A note on whether the GC DWARF data gives a usable `Car` layout that matches the PC offsets

## Comments

**2026-10-17 (implementer, branch `ticket/02-gc-rumble`).** Write-up is in `docs/research/gc-rumble.md`. Still open:

- **The r13/r2 box is not ticked: it is done only in a copy.** `D:\GhidraProjects\NFSU2_GC` was locked by another Ghidra MCP process for the whole session (`LockException`, even read-only). `r13 = 0x80474DE0` (`_SDA_BASE_`) and `r2 = 0x80484DE0` (`_SDA2_BASE_`) were set over `0x80003100`-`0x80315207` and saved in a copy of the project (`GC02`, in the agent scratchpad). Someone needs to apply the same two values to the shared project once it is free, then re-run auto-analysis so the r13 xrefs get created.
- **Every PC mapping is unconfirmed.** Each row in §7 needs a live check on `speed2.exe` (tickets 04 and later).
- **A few GC field meanings are inferred, not checked in Dolphin:** the impact mass factor, body type 1 = static, the Shock Bottom input `car+0x368`, and the Shock Sway angular-acceleration term.

- 2026-10-17 (implement-spec): Code-side work merged to `feature/ug2-rumble` (bba6cea), including the code-review fixes. The unchecked boxes above need a human: in-game play-testing or live observation (see the manual steps in earlier comments). Set to resolved once they pass.
