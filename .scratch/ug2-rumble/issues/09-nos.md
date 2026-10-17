# 09: NOS

**What to build:** Engaging nitrous gives a short kick, then a faint sustain while it burns.

**Blocked by:** 06.

**Status:** ready-for-agent

- [ ] The NOS-engaged signal found, confirmed with telemetry and written up. Leads: the nitrous stage computed from the remaining fraction, the HUD nitrous update, and the drivetrain's nitrous elapsed/remaining
- [ ] NOS state added to the car snapshot and the telemetry log
- [ ] A rising edge plays the engage kick; a faint sustain plays while NOS is active and stops when it ends or runs out
- [ ] Host tests cover the rising edge, the sustain, and no kick while the state is just held
- [ ] Verified in game on short bursts and full-length NOS
