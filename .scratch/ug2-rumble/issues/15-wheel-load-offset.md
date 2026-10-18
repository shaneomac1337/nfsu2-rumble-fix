# 15: Wheel loads read 0

**What to build:** Bumps and landings work in game. In the first live drives (2026-10-17, fix/idle-rumble), the four wheel loads at `car+0x370` read 0.000 on every frame, including over kerbs, jumps and crashes, so the load-spike detector from ticket 07 never fires.

**Blocked by:** None (can start immediately).

**Status:** ready-for-agent

- [ ] The real per-wheel load (or suspension compression) found in Ghidra, starting from the PC FF code `0x406460` (which jolts when the summed loads at `car+0x370` exceed 0.05) and the mover's per-wheel export `0x5A5540`. Work out whether `car+0x370` is filled only while an FF device is present, or is the wrong field
- [ ] The offset fixed in the car reader, and the evidence written up in `docs/research/car-snapshot.md` §1 and §4
- [ ] Host tests still cover load-spike bumps and landings through the detectors
- [ ] Verified with telemetry on one drive over kerbs, a jump and a landing: `load0-3` change, and `bump`/`landing` fire

## Comments
