# 06: First real rumble: impacts

**What to build:** Crashing in UG2 makes the pad rumble. This is the first complete path from the game to the pad (car snapshot, detected impact, rumble core, XInput), plus every case where the rumble must stop.

**Blocked by:** 04, 05.

**Status:** ready-for-human

- [x] An impact is detected when speed drops by more than 4 m/s, with a 0.15 s minimum gap, and plays an impact pulse scaled by the size of the drop and by the Impacts setting
- [x] Rumble goes to pad 0 by default; an ini key selects pad 0–3 or the last active pad
- [x] The motors stop in all of these cases: paused; in menus, the garage and the FE preview; in replays; when the game loses focus; on DLL detach; when the watchdog sees the ticks stop
- [x] Host tests cover: an impact on a drop, no impact below the threshold, the minimum gap, silence in every non-driving state, pad selection
- [ ] Verified in game with XtendedInput 2.7: wall hits and car hits rumble, and pausing, alt-tab, replays and quitting all stop the motors

## Comments

- Layout:
  - `src/inc/RumbleDetectors.h` (pure) holds the UG2 detectors. Each detector is one section: a state struct and a `RumbleDetect<Name>(state, input, events)` function. `RumbleDetectEvents` runs them all, and resets them outside Driving and Countdown.
  - `src/inc/RumblePlayer.h` (pure) has `RumblePlayer` (sample + focus → detectors → `RumbleDevice` → backend; `Watchdog`, `Stop`) and `RumblePadPicker` (last active pad).
  - In `dllmain.cpp`, `OnTick` calls `gPlayer.Tick` under a critical section. A watchdog thread (every 50 ms) calls `gPlayer.Watchdog(now, GameHasFocus())` and, with `Pad = -1`, polls `XInputGetState` every 0.25 s for the picker. The thread pins the module.
- The impact is the speed-drop rule on |velocity|: a drop of more than 4 m/s in one tick, at least 0.15 s after the last impact. A tick more than 0.25 s after the previous one is not compared (hitches, loads). Strength is 0.25 at 4 m/s and rises linearly to 1.0 at 16 m/s; the core then applies Impacts × Intensity. Pulse: the core's GC Small envelope on the light motor, plus Big on the heavy motor above 0.4. Deviations from the GC are in `docs/research/gc-rumble.md` §8.1.
- The pad key is `[Rumble] Pad`, documented in `data/NFSU2_Rumble.ini`: `0`–`3` picks that pad, `-1` follows the last pad whose input changed (starting on, and falling back to, the first connected pad). Anything else gives pad 0. The startup log line now shows `Pad=`.
- Focus means the foreground window belongs to the game's process (`GetForegroundWindow` → `GetWindowThreadProcessId` vs `GetCurrentProcessId`). An unfocused tick plays as Paused.
- Telemetry: the CSV now ends with `focused` and every `RumbleEvents` field (`impact,landing,bump,bumpStrength,scrapeSpeed,gearShift,nosEngage,shiftCue`). Later detectors show up there without touching the logger.
- Known risk: a car reset or respawn that drops |velocity| by more than 4 m/s in one tick reads as an impact. Check in game (step 6). If it fires, gate it on a reset signal, or let ticket 13's collision events replace the rule.
- Tests: `tests/RumbleDetectorTests.cpp` and `tests/RumblePlayerTests.cpp`, plus Pad cases in `RumbleConfigTests.cpp` and the event columns in `RumbleGameTests.cpp`. 102 cases pass in Debug and Release.

### Manual steps (in game, XtendedInput 2.7 + Widescreen Fix, Xbox pad on slot 0)

1. Copy `build\Release\NFSU2_Rumble.asi` and `data\NFSU2_Rumble.ini` to `scripts\`. Set `Telemetry = 1`. Start the game. `NFSU2_Rumble.log` should show `Enabled=1 Telemetry=1 Pad=0, hooked ...`.
2. In a quick race, drive into a wall at about 20 m/s. The pad gives a strong double-motor hit that dies away in about 1 s. Brush a wall gently at a shallow angle: the hit is light (right motor only) or there is none.
3. Ram an AI car, then nudge one. Both rumble, and the ram is clearly stronger. Brake hard from top speed without hitting anything: no rumble.
4. Hit a wall, then press Esc at once. The motors stop within about 0.25 s and stay off in the pause menu. Resume: no stray hit.
5. Hit a wall and alt-tab at once. The motors stop immediately. While unfocused, nothing rumbles. Back in the game, it rumbles again on the next hit.
6. Wreck the car and let it reset (or use the reset key). Note whether the reset itself rumbles. The CSV shows `impact` > 0 on that line if it does.
7. Watch an instant replay of a crash: no rumble. The front end, garage and car preview: no rumble.
8. Hit a wall and quit the game right away (Alt-F4 too). The pad must not keep vibrating.
9. (The ini doesn't read `Impacts` yet. Ticket 14 adds it; the core already applies it, see the host tests.) Set `Pad = 1` with the pad on slot 0: no rumble. Set `Pad = -1` with two pads: the one you last touched rumbles.
10. In `NFSU2_Rumble_telemetry.csv`, the `impact` column is > 0 exactly on the hit ticks, and `focused` goes 0 while alt-tabbed.
11. Tick the in-game box when 2–8 hold.

- 2026-10-17 (implement-spec): Code-side work merged to `feature/ug2-rumble` (bba6cea), including the code-review fixes. The unchecked boxes above need a human: in-game play-testing or live observation (see the manual steps in earlier comments). Set to resolved once they pass.
