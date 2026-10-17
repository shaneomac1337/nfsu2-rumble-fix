# 11: Trigger rumble

**What to build:** On Xbox One and Series pads, LT rumbles with braking slip and RT with throttle slip and gear shifts. Auto mode keeps it off whenever it could reach the wrong device.

**Blocked by:** 08, 10.

**Status:** ready-for-agent

- [ ] Trigger rumble plays through Windows.Gaming.Input, loaded at runtime
- [ ] `ImpulseTriggers` values: 0 = off, 1 = always, 2 = auto (the default). Auto turns on only with exactly one non-Steam Xbox controller and otherwise falls back to plain rumble
- [ ] `TriggerIntensity` and `TriggerPedalScaling` behave as in MW
- [ ] The triggers stop in every stop case from ticket 06
- [ ] Host tests cover the auto-mode decision and pedal scaling
- [ ] Verified in game on a Series pad, and with a second pad connected to check the fallback
