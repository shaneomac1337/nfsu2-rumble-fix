# 06: First real rumble: impacts

**What to build:** Crashing in UG2 makes the pad rumble. This is the first complete path from the game to the pad (car snapshot, detected impact, rumble core, XInput), plus every case where the rumble must stop.

**Blocked by:** 04, 05.

**Status:** ready-for-agent

- [ ] An impact is detected when speed drops by more than 4 m/s, with a 0.15 s minimum gap, and plays an impact pulse scaled by the size of the drop and by the Impacts setting
- [ ] Rumble goes to pad 0 by default; an ini key selects pad 0–3 or the last active pad
- [ ] The motors stop in all of these cases: paused; in menus, the garage and the FE preview; in replays; when the game loses focus; on DLL detach; when the watchdog sees the ticks stop
- [ ] Host tests cover: an impact on a drop, no impact below the threshold, the minimum gap, silence in every non-driving state, pad selection
- [ ] Verified in game with XtendedInput 2.7: wall hits and car hits rumble, and pausing, alt-tab, replays and quitting all stop the motors
