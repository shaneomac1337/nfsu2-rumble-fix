# 07: Surface effects

**What to build:** The pad tells the player about the road: bumps and landings, kerbs, off-road surfaces and a faint baseline, shaped after the GameCube envelopes.

**Blocked by:** 06, 02.

**Status:** ready-for-agent

- [ ] Bumps and landings detected from wheel-load spikes, played as pulses scaled by the size of the spike and by the Surface setting
- [ ] Kerbs felt as a quick run of hits, using the surface id resolved in tickets 02 and 04
- [ ] Off-road surfaces (grass, dirt, gravel) play a rougher texture than tarmac, scaled by speed
- [ ] The baseline is always present while driving and never louder than any event
- [ ] Pulse and texture shapes follow the matching GC envelopes; deviations are noted in the research note
- [ ] Host tests cover load-spike detection, the kerb and off-road textures, the baseline ceiling, ducking under an impact, and fatigue fade
- [ ] Verified in game on kerbs, jumps, grass and plain tarmac
