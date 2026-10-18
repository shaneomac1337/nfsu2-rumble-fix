# 03: Impact and landing punch-and-rattle

**What to build:** The spec's "Impact and landing pulse" decision: a new heavy-motor envelope replacing the GameCube Big envelope for impacts and landings (full for about 120 ms, ended by about 0.3 s), with a short light-motor rattle tail after it (well under the old 1.2 s). The heavy motor still joins only above the 0.4 strength gate. Record the divergence from the GC shape in `docs/research/gc-rumble.md` (ADR 0002).

**Blocked by:** 02

**Status:** ready-for-agent

- [x] Strong impact: heavy at full on the first tick, heavy = 0 by about 0.3 s, light still non-zero just after
- [x] Weak impact (and a light tap on a car): heavy = 0, light > 0
- [x] Landings use the same shape, gated the same way
- [x] Ducking still works while the punch plays
- [x] `docs/research/gc-rumble.md` notes the divergence
- [x] Old Big-tail tests updated, not deleted

## Comments

- 2026-10-18 (branch `ticket/03-impact-pulse`): `ImpactPunchPoints` `(0,255)(.12,255)(.3,0)` on the heavy motor and `ImpactRattlePoints` `(0,255)(.05,200)(.12,110)(.55,0)` on the light motor replace Big and Small for impacts and landings (`RumbleEffects::StartEvents`); the 0.4 heavy gate is unchanged. Small and Big were then unused and are removed from `RumbleCore.h`. New tests in `tests/RumbleImpactTests.cpp` (strong punch ends by 0.3 s with the rattle after it; weak hits light-only; landings same shape and gate; off-road roll stays ducked after the punch while the rattle plays). Updated in `RumbleCoreTests.cpp`: the hard-hit test now checks the hit is over by 0.8 s (was 1.3 s), and the floor-cut comment. `gc-rumble.md` §8.1 Impact and Surface notes record the divergence.
  - Open: the rattle is a linear fade, not a textured rattle; the 0.55 s length and the 110 knee are first guesses for tuning in play.
