# 08: Car effects: gear knock, engine, countdown

**What to build:** The player feels the car itself: a knock on each gear change, a faint engine texture following RPM, and only engine and baseline during the pre-race countdown.

**Blocked by:** 06.

**Status:** ready-for-agent

- [ ] A gear change is detected from the gear field changing and plays the knock from the `GearShift` preset (off, low, medium, strong, max; default medium)
- [ ] An engine texture follows RPM faintly, scaled by the Car setting
- [ ] Only engine and baseline play during the countdown
- [ ] Host tests cover the gear edge (up and down, with no knock while the gear is steady), each preset, and the countdown rule
- [ ] Verified in game with manual and automatic shifting and on a race start
