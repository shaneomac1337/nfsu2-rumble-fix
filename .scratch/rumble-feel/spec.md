# Spec: rumble feel retune (heavy motor for pulses, motor floor)

Status: resolved

Source research: `docs/research/racing-rumble-best-practices.md`. Decisions: `docs/adr/0003-heavy-motor-for-pulses-and-rough-ground.md` (and ADR 0001, 0002). Vocabulary: `GLOSSARY.md` (Baseline, Motor floor and Redline hint were sharpened or added for this spec).

## Problem Statement

The rumble works and the events are well chosen, but the pad feels mushy and busy. Telemetry from four driving sessions shows the heavy (left) motor running on essentially every driving tick, almost always at 1-10 % (typically 4-6 %), with no event behind it about 60 % of the time and in unbroken runs of up to 156 s. Even at a standstill it holds about 1 %, from the engine's idle hum. A heavy eccentric-mass motor at those levels barely spins: instead of a soft rumble it gives a dull, slow wobble that numbs the hand and hides the impacts, landings and kerbs that should stand out. Every bump and the default gear knock also hit the heavy motor, so a kerb strip or a run of shifts machine-guns it. Impacts trail off over 1.2 s, so the heavy motor spends most of each hit fading through the range where it feels like mush.

## Solution

The heavy motor plays only short pulses (impacts, landings, hard bumps, the NOS kick, the strong and max gear knocks) and a steady roll on off-road and water. Everything continuous moves to the light motor and the triggers. Each motor has a **motor floor**: anything weaker than it plays as nothing, so a motor is either off or clearly felt. Impacts become a short heavy punch with a light-motor rattle as the tail. Bumps live on the light motor, with the heavy motor joining only for hard ones. While driving, the running engine plays only a faint **engine shimmer** on the light motor, with a **redline hint** on top near the top of the revs (not in drag races); the stronger idle hum plays only in the countdown. A standalone calibration tool lets the player find where their pad's motors actually start, so the floor is set from a measurement and not a guess. The ini keys don't change.

## User Stories

1. As a pad player, I want the heavy motor to be still while I cruise on smooth tarmac, so that my hands don't go numb and hits stand out.
2. As a pad player, I want the pad to be completely silent when my car is stopped outside the countdown, so that a standstill feels like a standstill. (Briefly changed on 2026-10-18 to a faint engine shimmer at a standstill, then back to silence at the user's request after a test; the shimmer stayed while the car moved, until it went too, see story 45.)
3. As a pad player, I want a faint light-motor hiss on smooth road while I move, so that speed still has some feel. (Changed 2026-10-18 at the user's request: the road Baseline felt too strong and noticeable on smooth road and is gone; the hiss became the engine shimmer, which later went too: a straight is now silent, see story 45.)
4. As a pad player, I want the light motor to fade to nothing as I slow to a stop, so that it never buzzes at the lights. (It was the Baseline, then the engine shimmer; since story 45 it is the tyre feel, which fades out towards 1 m/s.)
5. As a pad player, I want a wall hit to start with a full heavy-motor punch, so that the hit lands instantly and the motor reaches speed.
6. As a pad player, I want the heavy part of a hit to be over within about a third of a second, so that the motor never drags through a mushy fade.
7. As a pad player, I want a short light-motor rattle after a hit, so that the car still feels shaken without a long heavy tail.
8. As a pad player, I want a light tap on another car to rumble only the light motor, so that taps and crashes feel different.
9. As a pad player, I want landings from jumps to use the same punch-and-rattle shape as impacts, so that big landings feel weighty and small ones light.
10. As a pad player, I want every kerb and bump to tick the light motor, so that I feel the track edge clearly.
11. As a pad player, I want only hard bumps to add the heavy motor, so that a kerb strip doesn't machine-gun my hands.
12. As a pad player, I want the front-then-rear double knock of crossing a kerb kept, so that kerbs still read as kerbs.
13. As a pad player, I want the default gear shift to be a crisp light-motor and right-trigger tick, so that shifts are precise and not thuds.
14. As a pad player who likes a heavy shift, I want the strong and max gear presets to keep the heavy motor, so that I can still choose a big knock.
15. As a pad player, I want the low gear preset to tick only the trigger, so that shifts are barely there when I pick low.
16. As a pad player on an older pad without trigger motors, I want the medium shift still felt on the light motor, so that I don't lose shift feel.
17. As a pad player, I want the engine to be only a faint light-motor shimmer while I cruise, never on the heavy motor, so that it says the engine is on without adding a heavy bed under everything. (Changed 2026-10-18 at the user's request; it was "silent". Later the same day the shimmer went again, story 45: driving, the engine plays only the redline hint.)
18. As a pad player, I want a light buzz near the top of the rev range, so that I know when to shift.
19. As a drag racer, I want no redline hint in drag races, so that the Perfect and Missed shift-timing cues are the only shift signal there.
20. As a pad player on the grid, I want the engine idle hum during the countdown, so that the start still feels alive.
21. As a pad player, I want wheelspin to buzz the light motor and the right trigger, not the heavy motor, so that it reads as a tyre effect.
22. As a pad player, I want lockup to buzz the light motor and pulse the left trigger, without the heavy stutter, so that braking feels sharp and not muddy.
23. As a pad player, I want slides to play on the light motor and triggers only, so that drifting long corners doesn't drown my hands.
24. As a pad player, I want a barrier scrape to play on the light motor only, so that grinding differs from hitting.
25. As a pad player, I want the NOS kick to stay a heavy pulse, so that engaging NOS still shoves.
26. As a pad player, I want the NOS sustain to stay off the heavy motor, so that a long burn doesn't numb the hand.
27. As a pad player, I want off-road to keep a steady heavy roll that grows with speed, so that dirt feels heavy and slow.
28. As a pad player, I want the off-road grain on the light motor, so that the texture is felt as texture, not as a blurred heavy hum.
29. As a pad player, I want water to keep a steady heavy drag, so that driving through water feels like resistance.
30. As a pad player, I want rough surfaces to rattle only the light motor, so that cobbles and gravel feel quick and fine.
31. As a pad player, I want each motor to be either off or clearly on, so that I never feel a motor struggling to spin.
32. As a pad player who lowers Intensity or a category, I want weak effects to drop out rather than turn to mush, so that what remains is still crisp.
33. As a pad player, I want effects that fade out to stop cleanly when they pass under the floor, so that tails don't buzz at a barely-spinning level.
34. As a pad player, I want a calibration tool that steps each motor through low levels, so that I can tell where my pad starts to spin.
35. As the maintainer, I want the calibration tool to run without the game, so that measuring a pad takes a minute.
36. As the maintainer, I want the measured floors stored as constants in the core, so that players don't need another ini key.
37. As a pad player, I want my existing `NFSU2_Rumble.ini` to keep working unchanged, so that the retune needs no setup.
38. As a pad player, I want ducking and the fatigue fade kept, so that the parts that already work stay.
39. As a pad player, I want each motor to take the strongest effect, never the sum, so that stacked effects don't overload it.
40. As a pad player, I want the trigger layout (LT braking slip, RT throttle slip, shifts and cues) kept, so that triggers still mean what they meant.
41. As a tuner, I want telemetry to keep logging the final motor levels after the floor, so that I can check the retune against a session.
42. As a tuner, I want the ini comments to say that `LeftMotorScale` scales the heavy pulses, so that I know what it changes now that the heavy motor carries only pulses.
43. As a pad player, I want some vibration when I press the gas and a felt relief when I release it, so that the throttle has a feel of its own. (The user's request, 2026-10-18: "when I press the gas there should be some vibration, however there should be felt some relief when I release the gas". Withdrawn the same day, story 45: on full-throttle straights it was still too much.)
44. As a pad player, I want smooth road and kerbs to play no road texture, so that cruising on tarmac is calm and the only steady feel is the engine shimmer, faint off the gas and growing with the pedal. (The user's request, 2026-10-18: the road rumble on smooth road felt too strong and noticeable.)
45. As a pad player, I want the steady feel to come from the tyres working, so that a straight is calm and a corner tells me how hard the tyres are loaded, with each kind of tarmac feeling different. (The user's request, 2026-10-18: "it would end up on the tyres so if tyres are little bit in the use like turning etc it would vibrate ... I dont like too much that it vibrates if i just drive straight", and "it should reflect tarmac change".)

## Implementation Decisions

- **Motor roles (ADR 0003).** The heavy motor takes only pulses and the off-road and water roll. Each continuous texture (Baseline, retired 2026-10-18; engine, NOS sustain, wheelspin, lockup, slides including the per-surface skid wave, scrape) has its heavy-motor share removed. Each keeps or gains its light-motor and trigger share. Slides aren't named in the decisions; they follow from "no heavy-motor textures except rough ground".
- **Motor floor.** The mixer applies a per-motor floor to the final level, after Intensity, motor scales, category scales, ducking and fatigue. Below the floor, that motor outputs 0; at or above it, the level passes unchanged (no remap). Two hidden constants in the core, one per motor. Measured with the calibration tool on the maintainer's pad: heavy 10 % (a clear rumble from there); light kept at 8 %, since below about 20 % the light motor shimmers, and that shimmer is the intended faint texture (the Baseline then, the off-gas engine shimmer since 2026-10-18). Both motors make sound from 2 %. The floor doesn't apply to the trigger motors.
- **Impact and landing pulse.** A new heavy-motor envelope replaces the GameCube Big envelope for impacts and landings: full strength for about 120 ms, ending by about 0.3 s. The light motor plays a short rattle tail after it (tunable, well under the old 1.2 s). The heavy motor still joins only above the existing 0.4 strength gate. The divergence from the GameCube shape gets recorded in `docs/research/gc-rumble.md`, as ADR 0002 requires.
- **Bumps and kerbs.** The light motor plays every bump with the current knock shape. The heavy motor joins only for bumps above about 0.3 strength. Kerb runs aren't blended into a single texture.
- **Gear-shift presets.** Low: trigger only. Medium (default): light motor plus right trigger, no heavy. Strong and Max: unchanged, keeping the heavy motor. The ini key and its 0-4 range are unchanged.
- **Engine texture.** While driving, it plays as the engine shimmer: light motor only, about 9 % (just over the light floor) whenever the engine turns in a moving car (1 m/s and up), at any revs, drag races included; a stopped car is silent (the user's request, 2026-10-18). The redline hint plays on top, the stronger of the two winning: light motor only, from about 85 % of the rev range, growing towards the top, and silent in drag races and in a stopped car. The shimmer was the user's request on 2026-10-18 after the first retune (it had been silent while driving apart from the hint); it has its own fatigue, so a long cruise doesn't wear down the hint. In the countdown, it plays the idle hum. The hum's heavy-motor share then falls under the floor, so it should be retuned to land on the light motor or above the heavy floor; the retune is the implementer's choice, and the countdown should still feel alive. The car snapshot gains a drag-race flag, carried from the game layer's existing drag detection.
- **Drag races (2026-10-18, the user's request: "there is no rumble" in drag).** The game drives a drag run in driver type 2 (it steers, the player shifts), which the autopilot gate silenced; type 2 with the drag flag now drives. A drag run is all straight, so the engine keeps the grid hum (light motor, 14 % at idle to 22 % near the top) for the whole run while moving, building with the revs and dropping at each shift; the default gear knock (medium) plays as strong there, with the heavy motor. The redline hint stays off and the shift-timing cues stay.
- **Tyre feel (2026-10-18, the user's request, story 45).** Replaces the engine shimmer and the throttle feel. It follows the cornering share, how much of the car's weight has moved across to one side (wheels 0+3 against 1+2, unsigned, from the wheel loads); the first drives with loads showed straights at 0-0.03, weaving and gentle bends at 0.1-0.3, proper corners at 0.5 and up. From a share of 0.12 to 0.7 it grows from nothing to full, smoothed (0.12 s in, 0.25 s out) and faded out towards a standstill below 8 m/s. It plays through a grip wave per surface class on the light motor only: from just under the light floor to about 16 % (13 % on wet road, 11 % in water), with a grain that tells the surfaces apart; tarmac splits into plain road, wet road (ROAD_WET), concrete (SIDEWALK, ROAD_BRIDGE) and metal (METAL), none of them with a road texture. The smooth level under the grain decides on or off, so the grain never chops it around the floor. Category Tyres, with its own fatigue state. Driving, the engine plays only the redline hint; the gas plays nothing of its own. No new ini keys.
- **Throttle feel (2026-10-18, the user's request, story 43; withdrawn the same day for the tyre feel).** The engine shimmer becomes throttle-coupled. Off the gas (pedal under 10 %) in a moving car it is the faint shimmer as before. On the gas it grows with the pedal, three quarters from the pedal and a quarter from the share of the rev range, up to 20 % on the light motor at full gas and full revs: well under the medium gear knock and the impact pulses, the strongest of it and the redline hint winning. The pedal is smoothed: the feel swells in over 0.10 s from nothing to full gas and falls back to the shimmer over 0.12 s, quick enough to read as relief and smooth enough not to click. It is a Car texture with its own fatigue state, so ducking and the fatigue fade apply and the fade stops at the light floor. The swell is a press, not a state: with the pedal held it holds 0.3 s, then settles back to the shimmer over 0.7 s (a later test drive the same day found a held swell plus the RT hum a constant buzz on full-throttle straights, "too strong when just driving"). A stopped car stays silent, the countdown hum is unchanged and the heavy motor stays out (ADR 0003). A right-trigger throttle buzz shipped briefly and was removed after that drive: the gas alone plays nothing on the triggers. Category Car. No new ini keys.
- **Rough ground.** Off-road and water: the heavy channel becomes a steady speed-scaled level (no wave), and the wave and grain move to the light channels. Rough: no heavy channel, light-motor rattle only. Tarmac and kerb roll: the light-motor Baseline only. **Changed 2026-10-18 (the user's request, story 44):** the Baseline is removed; tarmac and kerbs play no road texture (kerb knocks are events and stay), and on smooth road the engine shimmer is the only steady feel. Off-road, water (its light hiss included) and rough are unchanged.
- **Unchanged.** Ini keys and defaults, ADR 0001's single switch, ducking, fatigue fade, strongest-not-sum mixing, the trigger layout and pedal coupling, the NOS kick, and the shift-timing cue.
- **Calibration tool.** A standalone console program built alongside the tests. It drives one XInput pad directly, with no game and no Windows.Gaming.Input. It steps one motor at a time through low levels (for example 0-40 % in small steps, each held long enough to feel, with silence between steps) and prints the level as it plays. It ships nothing and needs no ini.
- **Ini text.** Only the comments change: `LeftMotorScale` now scales the heavy pulses and rough-ground roll, and the GearShift preset descriptions are updated.

## Testing Decisions

- A good test drives the public seam with a car snapshot, the detected events and settings, then asserts the motor and trigger levels. It never inspects envelopes, state structs or constants directly.
- **Main seam: `RumbleEffects::Update`.** Every feel change is tested here, for example:
  - Driving straight on any smooth road gives 0 on both motors, on or off the gas, engine running or not (since story 45). A corner gives heavy = 0 and a light level that grows with the cornering share, different per surface, under the medium gear knock and every event; straightening eases it out through the floor without flicker.
  - A standstill outside the countdown gives heavy = 0, and light = 0, with the engine running or not.
  - A strong impact gives heavy at full on the first tick and heavy = 0 by about 0.3 s, with light still non-zero just after.
  - A weak impact gives heavy = 0.
  - A soft bump gives heavy = 0 and light > 0; a hard bump gives heavy > 0.
  - The medium shift gives heavy = 0, with light > 0 and the right trigger > 0; the strong shift gives heavy > 0.
  - Engine at mid revs while driving: silent (since story 45). Near the top of the revs: light > 0 and heavy = 0. Near the top in a drag race: silent. In the countdown: the idle hum is present.
  - Throttle feel (withdrawn, story 45; the gas on a straight now plays nothing on the motors or the triggers): in a moving car, light on the gas > light off the gas > 0, full gas > half gas, heavy = 0; lifting falls back to the shimmer within about 0.2 s; a stopped car on the gas is silent on the motors; the gas alone gives 0 on the triggers; holding the gas settles back to the shimmer within about 1.5 s and pressing again swells again; a long full-throttle run stays at or above the light floor.
  - Wheelspin, lockup, slides, scrape and NOS sustain each give heavy = 0.
  - Off-road at speed gives a steady heavy level (no wave). Rough gives heavy = 0.
  - Floor: any non-zero output is at or above the floor, and lowering Intensity makes a weak effect drop to 0 instead of falling under the floor.
- **Second seam: `RumbleMakeCarSnapshot`.** One test that the drag flag reaches the snapshot.
- Existing tests that encode the old feel (heavy-motor textures, the Big tail, medium-shift heavy, bump heavy) get updated to the new behaviour, not deleted.
- **Prior art:** `RumbleCoreTests`, `RumbleTyreTests`, `RumbleSurfaceTests`, `RumbleCarEffectsTests`, `RumbleNosTests`, `RumbleTriggerTests` and `RumbleShiftCueTests` (doctest, host-side, driving the same seams).
- The calibration tool has no automated tests: it's a manual measuring tool.

## Out of Scope

- New ini keys (no user-facing floor, engine or road sliders).
- A perceptual output curve (an exponent on the levels). Revisit only if the calibration shows it's needed.
- Blending a run of kerb hits into one texture.
- Changing detectors, collision hooks or which moments rumble.
- Trigger-motor retuning beyond the gear-preset change.
- Removing the uncommitted `[DEBUG-wgi]` logging: it stays in the working tree and is never committed.

## Further Notes

- **Order:** the calibration tool first. The player measures their pad, the floor constants get set from it, and then the routing changes land. The routing work can start with the provisional floors.
- **Telemetry check:** after the retune, a short session should show the heavy motor at 0 for most driving ticks, and non-zero mainly during pulse events and on off-road or water.
- All numbers marked "about" are starting points for tuning in play, not contracts. Tests should assert relations (0 / non-zero / at or above the floor / ends by), not exact percentages.
