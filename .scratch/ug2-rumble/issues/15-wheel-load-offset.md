# 15: Wheel loads read 0

**What to build:** Bumps and landings work in game. In the first live drives (2026-10-17, fix/idle-rumble), the four wheel loads at `car+0x370` read 0.000 on every frame, including over kerbs, jumps and crashes, so the load-spike detector from ticket 07 never fires.

**Blocked by:** None (can start immediately).

**Status:** ready-for-human

- [x] The real per-wheel load (or suspension compression) found in Ghidra, starting from the PC FF code `0x406460` (which jolts when the summed loads at `car+0x370` exceed 0.05) and the mover's per-wheel export `0x5A5540`. Work out whether `car+0x370` is filled only while an FF device is present, or is the wrong field
- [x] The offset fixed in the car reader, and the evidence written up in `docs/research/car-snapshot.md` §1 and §4
- [x] Host tests still cover load-spike bumps and landings through the detectors
- [ ] Verified with telemetry on one drive over kerbs, a jump and a landing: `load0-3` change, and `bump`/`landing` fire

## Comments

### Implementation, 2026-10-18 (branch `ticket/15-wheel-loads`)

- RE, static only: `docs/research/car-snapshot.md` §4 "Wheel loads". `car+0x370` is the wrong field. It is aux `+0x330`, which nothing writes except a reset to 0 (`0x5920B0`). The export `0x5A5540` fills every per-wheel array around it but not that one. The FF code only reads it, so an FF device makes no difference. The game's own FF load jolt never fires on PC either.
- The real load is `car+0x350+4i`, the tyre's normal load `wheel+0x164`. `SetContact 0x59D160` sets it from the suspension arm's spring force, × a slope factor of 0.3-1, and to 0 off the ground. `PrepareForces 0x5A8280` uses it as the grip limit. At rest the four loads sum to `mass × 9.8`, the preload `RefreshLoads 0x5AB990` gives the springs (`bodyGravity 0x7FBEF0` = 9.8).
- Code: `CarReader.cpp` reads `car+0x350` and the mass `*(car+0x20)+0x110`. `RumbleUG2Car` gained `mass`. `RumbleMapLoads` (`RumbleGame.h`) divides each load by `mass × 9.8`, so the snapshot's `load[]` is each wheel's share of the car's weight (sum 1 at rest, 0 in the air). The load-spike detector now sums the snapshot's loads instead of the raw ones. Its thresholds and shape are unchanged and read in car weights: a bump from 0.2 above the running level, a landing from 2, full strength at 4.
- Telemetry: `load0-3` are the raw game loads. A new `mass` column follows `load3`.
- Tests: the snapshot's weight shares (worked example: mass 1.25, 3.0625 per wheel → 0.25), no mass → no loads, and a kerb bump plus a jump landing driven from raw tyre loads through `RumbleDetectEvents`. The existing load-spike tests now build raw loads from car weights. 254/254 pass.
- Box 4, for the drive (kerbs, a jump, a landing), see §4 "Live check":
  - On a straight, `load0-3` sit near `mass × 9.8 / 4` each, and `mass` stays constant and non-zero.
  - A wheel with `ground` 0 has load 0.
  - Over a kerb the front pair jumps, then the rear. On a landing all four spike far above rest.
  - `bump` fires on kerbs, `landing` on the landing, and neither fires on smooth road.
  - If smooth road keeps firing `bump`, raise `RUMBLE_LOAD_MIN_SPIKE`. If landings come out as bumps, lower `RUMBLE_LOAD_FULL_SPIKE`.

### Drive feedback, 2026-10-18 (branch `ticket/15-wheel-loads`)

- The drive (380 s, plain road only) confirmed the field: the resting sum is `mass × 9.8`, ~1.7-1.9 car weights with downforce at 20-60 m/s. The thresholds were wrong. Evidence and replay table in `docs/research/car-snapshot.md` §4 "Wheel loads, live".
- Bumps are now relative to the running level: the load has to double it (road ripples reach ~1.6×). Landings need the car in the air first: ≥2 wheels off the ground within 0.3 s, then a rise of 1.5 car weights over the load in the air. Strength is the larger of rise ÷ 4 and air time ÷ 1 s. One spell in the air lands once. Without air every spike is at most a bump.
- Offline replay of the CSV through a copy of the detector, before → after: steady-road bumps 63.6/min → 5.4/min (median gap 0.33 s → 5.6 s). Landings without preceding air 13 → 0, with air 1 → 4. The t ≈ 169.8 s jump went from a 0.45 bump to a full-strength landing at its touchdown (t ≈ 171.5 s).
- Host tests through `RumbleDetectEvents` with traces shaped like the CSV: washboard road under downforce, a one-tick 14-car-weight dip and a sustained compression (bumps, no landing), the jump (one full landing, a later dip spike is a bump), a short crest hop landing lighter than the jump, a bounce that lands once.
- Still open (box 4): no kerb in this drive, so a kerb strike vs the doubled-level bump threshold is unchecked. The next drive should cross kerbs and a pavement.
