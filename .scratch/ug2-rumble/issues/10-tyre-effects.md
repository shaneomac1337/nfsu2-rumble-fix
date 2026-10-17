# 10: Tyre effects

**What to build:** The pad tells the player about grip: wheelspin on a hard launch, lockup under hard braking, and a slide building at the limit.

**Blocked by:** 06.

**Status:** ready-for-agent

- [ ] Brake and handbrake inputs and per-wheel slip and skid found on the car, confirmed with telemetry and written up
- [ ] These fields added to the car snapshot and the telemetry log
- [ ] Wheelspin, lockup and slide textures follow slip and are scaled by the Tyres setting
- [ ] Host tests cover each texture rising and falling with slip, and silence while the tyres grip
- [ ] Verified in game: a launch, a panic stop, a handbrake turn and a drift
