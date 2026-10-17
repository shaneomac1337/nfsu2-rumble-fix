# 10: Tyre effects

**What to build:** The pad tells the player about grip: wheelspin on a hard launch, lockup under hard braking, and a slide building at the limit.

**Blocked by:** 06.

**Status:** ready-for-human

- [ ] Brake and handbrake inputs and per-wheel slip and skid found on the car, confirmed with telemetry and written up
- [x] These fields added to the car snapshot and the telemetry log
- [x] Wheelspin, lockup and slide textures follow slip and are scaled by the Tyres setting
- [x] Host tests cover each texture rising and falling with slip, and silence while the tyres grip
- [ ] Verified in game: a launch, a panic stop, a handbrake turn and a drift

## Comments

### Implementation (branch `ticket/10-tyres`)

- RE, static only: `docs/research/car-snapshot.md` section 5. Brake is input +0x214 and handbrake +0x210 (not swapped: `DistributeBrakes 0x5A4D80` splits +0x214 by brake bias over all wheels and +0x210 over the rear wheels only, table `{0,0,1,1}` at `0x7FC074`). Per wheel, the car holds the mover's copies: on the road `car+0x390+i`, slip `car+0x3B4+8i`, skid `car+0x3B8+8i` (m/s), written by the export `0x5A5540` from `PrepareForces 0x5A8280`. Wheels 0-1 front, 2-3 rear.
- `RumbleUG2Car` gained `ground[4]`, `slip[4]`, `skid[4]`; `CarReader.cpp` reads them; `RumbleMapTyres` fills the snapshot's `onGround`, `slip`, `skid` (zero on a wheel in the air, slip negated while reversing).
- Telemetry: twelve columns at the end of the line, `ground0-3,slip0-3,skid0-3` (raw).
- The textures are the core's MW `MixTyres` unchanged (lockup, wheelspin, slide, Tyres category, plus the LT/RT trigger effects for ticket 11).
- Tests: `tests/RumbleTyreTests.cpp` (through `RumblePlayer`): each texture rises with slip and stops when the tyres grip, silence at 1 m/s of slip, Tyres 0.5 halves and 0 silences each one, wheels in the air are silent, the reverse sign, the snapshot mapping and the telemetry columns.

### Manual steps (not done: needs the game)

With `Telemetry=1`, XtendedInput 2.7 and Widescreen Fix, in a quick race on a RWD car, then a FWD car:

1. Stand still, full throttle from a standstill: the rear (RWD) or front (FWD) `slip` columns go well above 3 and the pad whirrs; it stops as the car hooks up.
2. At 30+ m/s press the brake fully: `brake` goes to 1, `handBrake` stays 0 (if it is the other way round the two inputs are swapped after all). Locked wheels show `slip` near minus the speed; the pad judders until you let go or stop.
3. At speed pull the handbrake: `handBrake` 1, `brake` 0, only `slip2/slip3` go negative; the pad judders.
4. Drift through a long corner: `skid2/skid3` several m/s; the slide texture builds and fades as the car straightens.
5. A clean fast corner without sliding: note the rear `skid` values. If the slide texture plays here, it needs a higher threshold or the wheel's sliding flag (see the research note).
6. Take a jump: `ground0-3` read 0 in the air, 1 on landing.
7. Reverse and spin the wheels: check the slip sign (the snapshot flips it below -1 m/s).
8. Check nothing reads all-zero for a whole drive (`mover+0x84` zeroes the copies; unknown when it is set).
9. Write the results into `docs/research/car-snapshot.md` section 5 and tick the first and last boxes.


- 2026-10-17 (implement-spec): Code-side work merged to `feature/ug2-rumble` (bba6cea), including the code-review fixes. The unchecked boxes above need a human: in-game play-testing or live observation (see the manual steps in earlier comments). Set to resolved once they pass.
