# 05: Engine becomes the redline hint; drag flag in the snapshot

**What to build:** The spec's "Engine texture" decision. While driving the engine plays only as the redline hint: light motor only, from about 85 % of the rev range, growing towards the top, silent in drag races. In the countdown it plays the idle hum, retuned so it lands on the light motor or above the heavy floor (implementer's choice; the countdown should still feel alive). `RumbleCarSnapshot` gains a drag-race flag, filled by `RumbleMakeCarSnapshot` from the game layer's existing `dragRace` detection (`src/inc/RumbleGame.h`).

**Blocked by:** 02

**Status:** ready-for-agent

- [ ] Driving at mid revs: both motors 0 (no other effects running)
- [ ] Driving near the top of the revs: light > 0, heavy = 0
- [ ] Near the top in a drag race: light = 0
- [ ] Countdown: the idle hum is present (non-zero, at or above the floor)
- [ ] `RumbleMakeCarSnapshot` test: the drag flag reaches the snapshot
