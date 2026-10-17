# 13: Impacts from collision events

**What to build:** If the game's contact events can be read, impacts tell scrapes, wall hits and car hits apart and scale with force, not just with the speed drop.

**Blocked by:** 06.

**Status:** ready-for-agent

- [ ] The arguments of the contact events and of the audio collision wrappers reversed: impulse or closing speed, the other object's type, and the start and end of contact
- [ ] If usable: scrapes play a scrape texture, wall and car hits play impacts scaled by force, and the speed-drop rule stays as the fallback
- [ ] Host tests cover each kind of impact and the fallback
- [ ] Verified in game on barrier scrapes, wall hits and car hits
- [ ] If not usable: a write-up says why, and the speed-drop rule stays
