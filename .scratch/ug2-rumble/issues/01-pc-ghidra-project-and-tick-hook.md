# 01: PC Ghidra project and tick hook findings

**What to build:** A persistent Ghidra project for the PC v1.2 `speed2.exe`, with the troikoss/nfsu2-re symbols applied, and a research write-up that settles where the mod gets its tick and when that tick fires.

**Blocked by:** None (can start immediately).

**Status:** ready-for-agent

- [ ] An `NFSU2` project exists in the Ghidra projects folder, the exe hash matches the one in the tooling doc, and troikoss's `OriginalSymbols.ld` names are applied
- [ ] `0x406460`, `0x41dfc0` and `0x41e2c0` documented: prologue bytes (safe detour length), callers, calling convention, arguments
- [ ] Call frequency known (per frame or per physics substep), plus whether it fires in race, free roam, pause, replay, the pre-race countdown and the FE car preview, and how each was observed (static, x32dbg or Frida)
- [ ] Driving/paused gate decided between `*0x8900D8 == 4`, `*0x8654A4 == 3` and the pause state, with evidence
- [ ] The early returns in `0x406460` (human-car test, `car+0x18`, FF device present) documented, so the detour knows where it can read the car
- [ ] Findings written up in a research note, with the addresses credited to troikoss
