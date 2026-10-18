# 03: Impact and landing punch-and-rattle

**What to build:** The spec's "Impact and landing pulse" decision: a new heavy-motor envelope replacing the GameCube Big envelope for impacts and landings (full for about 120 ms, ended by about 0.3 s), with a short light-motor rattle tail after it (well under the old 1.2 s). The heavy motor still joins only above the 0.4 strength gate. Record the divergence from the GC shape in `docs/research/gc-rumble.md` (ADR 0002).

**Blocked by:** 02

**Status:** ready-for-agent

- [ ] Strong impact: heavy at full on the first tick, heavy = 0 by about 0.3 s, light still non-zero just after
- [ ] Weak impact (and a light tap on a car): heavy = 0, light > 0
- [ ] Landings use the same shape, gated the same way
- [ ] Ducking still works while the punch plays
- [ ] `docs/research/gc-rumble.md` notes the divergence
- [ ] Old Big-tail tests updated, not deleted
