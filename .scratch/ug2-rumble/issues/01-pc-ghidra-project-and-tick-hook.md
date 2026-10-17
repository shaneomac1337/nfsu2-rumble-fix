# 01: PC Ghidra project and tick hook findings

**What to build:** A persistent Ghidra project for the PC v1.2 `speed2.exe`, with the troikoss/nfsu2-re symbols applied, and a research write-up that settles where the mod gets its tick and when that tick fires.

**Blocked by:** None (can start immediately).

**Status:** ready-for-human

- [x] An `NFSU2` project exists in the Ghidra projects folder, the exe hash matches the one in the tooling doc, and troikoss's `OriginalSymbols.ld` names are applied
- [x] `0x406460`, `0x41dfc0` and `0x41e2c0` documented: prologue bytes (safe detour length), callers, calling convention, arguments
- [ ] Call frequency known (per frame or per physics substep), plus whether it fires in race, free roam, pause, replay, the pre-race countdown and the FE car preview, and how each was observed (static, x32dbg or Frida)
- [x] Driving/paused gate decided between `*0x8900D8 == 4`, `*0x8654A4 == 3` and the pause state, with evidence
- [x] The early returns in `0x406460` (human-car test, `car+0x18`, FF device present) documented, so the detour knows where it can read the car
- [x] Findings written up in a research note, with the addresses credited to troikoss

## Comments

**2026-10-17, implementer (branch `ticket/01-pc-tick-hook`).**

- **Write-up.** Findings are in `docs/research/pc-tick-hook.md`. The Ghidra project is `D:\GhidraProjects\NFSU2`, with all 818 troikoss `OriginalSymbols.ld` names applied. The exe hash matches.
- **Detour.** `0x406460` is `__thiscall(HumanSteering*, float input, int device)` with `RET 8`. It steals 6 bytes (`55 8B EC 83 E4 F0`), with a byte check on `55 8B EC 83 E4 F0 83 EC 24`. The car is `*(void**)ECX` at entry, before any early return.
- **Frequency.** It fires once per rendered frame per human car, not per physics substep. Driver type 2 calls it twice per frame (`0x4220ce`), so the detour has to de-duplicate.
- **Gate.** Gate on `**0x8900D8 == 4`; 6 means pause or in-game menu. Use `*0x8654A4 == 6` (GameFlowManager `RACING`) as a sanity check. NFSU-XI's `*0x8654A4 == 3` is the UG1 value; on UG2, 3 means `IN_FRONTEND`. The race stage is `**0x890118`, where 3 = countdown.
- **Box 3 stays open.** The frequency and the per-situation table are static only. These still need a live x32dbg or Frida session, with someone driving:
  - the observed call rate;
  - that it fires in free roam, and the free-roam race stage;
  - that it fires during the countdown;
  - that it doesn't fire in an offline pause;
  - whether it fires during replay playback, and the candidate replay flag `**0x8650B8`;
  - what driver type 2 (player record `+0x22c == 3`) is.

- 2026-10-17 (implement-spec): Code-side work merged to `feature/ug2-rumble` (bba6cea), including the code-review fixes. The unchecked boxes above need a human: in-game play-testing or live observation (see the manual steps in earlier comments). Set to resolved once they pass.
