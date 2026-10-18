# 04: Bumps on the light motor, gear presets, ini comments

**What to build:** The spec's "Bumps and kerbs" and "Gear-shift presets" decisions, plus the "Ini text" decision.
- Bumps: the light motor plays every bump with the current knock shape; the heavy motor joins only above about 0.3 strength. The front-then-rear double knock stays; no kerb-run blending.
- Gear presets: Low = trigger only; Medium (default) = light motor + right trigger, no heavy; Strong and Max unchanged. The ini key and its 0-4 range are unchanged.
- Ini comments only (`data/NFSU2_Rumble.ini`, and the README settings table if it mirrors them): `LeftMotorScale` now scales the heavy pulses and the rough-ground roll; GearShift preset descriptions updated.

**Blocked by:** 02

**Status:** ready-for-agent

- [x] Soft bump: heavy = 0, light > 0. Hard bump: heavy > 0
- [x] Medium shift: heavy = 0, light > 0, right trigger > 0. Strong shift: heavy > 0. Low shift: both motors 0, right trigger > 0
- [x] Medium shift light level clears the light floor (felt on pads without trigger motors)
- [x] Ini and README comments updated; keys and defaults unchanged
- [x] Old bump-heavy and medium-shift-heavy tests updated, not deleted

## Comments

- 2026-10-18 (branch `ticket/04-bumps-gears`): bumps always start the light-motor knock; the heavy knock starts only for `bumpStrength > 0.3`. GearShift low = right trigger only, medium = light motor 0.35 + right trigger 0.6 (no heavy); strong and max untouched. Ini and README comments updated (LeftMotorScale scope, preset descriptions); keys and defaults unchanged. Old tests updated: the bump test, the shift-preset tests (Core and CarEffects), "the gear knock is a Car effect" now checks the light motor, and "pulses do not fade" plus the two device routing tests use the strong preset so they still see a heavy knock. Nothing left open.
