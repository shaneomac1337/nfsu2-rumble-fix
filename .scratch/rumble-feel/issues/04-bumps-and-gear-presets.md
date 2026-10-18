# 04: Bumps on the light motor, gear presets, ini comments

**What to build:** The spec's "Bumps and kerbs" and "Gear-shift presets" decisions, plus the "Ini text" decision.
- Bumps: the light motor plays every bump with the current knock shape; the heavy motor joins only above about 0.3 strength. The front-then-rear double knock stays; no kerb-run blending.
- Gear presets: Low = trigger only; Medium (default) = light motor + right trigger, no heavy; Strong and Max unchanged. The ini key and its 0-4 range are unchanged.
- Ini comments only (`data/NFSU2_Rumble.ini`, and the README settings table if it mirrors them): `LeftMotorScale` now scales the heavy pulses and the rough-ground roll; GearShift preset descriptions updated.

**Blocked by:** 02

**Status:** ready-for-agent

- [ ] Soft bump: heavy = 0, light > 0. Hard bump: heavy > 0
- [ ] Medium shift: heavy = 0, light > 0, right trigger > 0. Strong shift: heavy > 0. Low shift: both motors 0, right trigger > 0
- [ ] Medium shift light level clears the light floor (felt on pads without trigger motors)
- [ ] Ini and README comments updated; keys and defaults unchanged
- [ ] Old bump-heavy and medium-shift-heavy tests updated, not deleted
