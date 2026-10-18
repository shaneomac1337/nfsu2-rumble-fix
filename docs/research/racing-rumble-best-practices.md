# Racing-game rumble: best practices, and how this mod compares

Date: 2026-10-18. Branch `fix/idle-rumble` at `8d6f1d6` (working tree had uncommitted `[DEBUG-wgi]` lines in `RumbleWin.h` / `dllmain.cpp`; they do not change any level). Research only: no code was changed.

**Question.** The user reports that the mod "overuses the big (low-frequency, left) motor, but at low percentages". What do platform holders, engine vendors, hardware makers and shipped racing games say about dual-motor rumble, and what should change in this mod's tune?

**Status of each claim.**
- **Primary**: read in a first-party document, API reference, spec, datasheet, patent or source code by the party that owns it, or a developer quoted by name about their own game.
- **Secondary**: someone else's code or write-up (emulators, open-source games, community guides). Used only as supporting evidence.
- **Inferred**: a conclusion drawn here from primary facts; not measured on an Xbox pad.
- **Unverified**: no primary source was found; treat as a hypothesis to test.

No measurement was taken on a real pad for this note. Nothing here reads the user's telemetry CSVs (they live in the game folder, outside this repo; see §6, follow-ups).

---

## 1. Summary

- **The mod keeps the heavy motor running at 1-6 % for essentially the whole time the car is moving**, from two always-on textures (engine and road baseline), and adds more low-level heavy-motor layers on top (NOS sustain, wheelspin, scrape, lockup stutter, the 1 s tails of the Big envelope). That is exactly the user's complaint, and it is the opposite of what every source below recommends (§4).
- **On an eccentric-mass (ERM) motor a low command is the worst possible output**: frequency falls in proportion to the drive and force with its square, and below a start voltage the motor may not turn at all (§2.2, PMD). A 2-6 % heavy-motor floor is most likely felt as a vague, mushy hum or nothing, while it still masks and adapts the hand to the vibrations that matter (§2.4).
- **Platform and vendor guidance agrees**: use haptics for discrete, causal events, avoid overuse, keep them optional and adjustable (Apple HIG, Xbox XAG 110, §3). Microsoft describes the left motor as "rough, high-amplitude" and the right as "gentler, more subtle" (§2.1), which makes the right motor the place for textures.
- **Racing games**: Turn 10 puts tyre slip *only* on the impulse triggers and keeps the body motors for RPM, suspension bumps and collisions (§4.1). The console UG2 itself (GameCube) plays nothing on smooth road at low input and only plays EngineRev during the countdown (§4.3, `gc-rumble.md`).
- **Top recommendations** (§7): take the heavy motor out of every continuous texture (engine, tarmac baseline, NOS sustain, wheelspin, scrape, lockup stutter); add a per-motor minimum effective level so the heavy motor is either off or clearly on; shorten heavy-motor envelopes to "kick, hold, cut" with no long low tail; let the light motor and triggers carry texture.

---

## 2. Hardware: what the Xbox motors can and can't do

### 2.1 What Microsoft documents (primary)

| Claim | Source |
|---|---|
| "The left motor is the low-frequency rumble motor. The right motor is the high-frequency rumble motor. The two motors are not the same, and they create different vibration effects." Values 0-65,535, "65,535 signifies 100 percent motor use." | [XINPUT_VIBRATION](https://learn.microsoft.com/en-us/windows/win32/api/xinput/ns-xinput-xinput_vibration) (Remarks, Members) |
| Xbox One pads have two body motors and two trigger motors: "the left motor provides rough, high-amplitude vibration, while the right motor provides gentler, more subtle vibration." The trigger motors "provide sharp bursts of vibration directly to the user's trigger fingers". | [Gamepad and vibration (UWP)](https://learn.microsoft.com/en-us/windows/uwp/gaming/gamepad-and-vibration), "Vibration and impulse triggers overview" |
| "For any value, the left motor produces a stronger vibration at a lower frequency than the right motor which—for the same value—produces a gentler vibration at a higher frequency. Even at the maximum value, the left motor can't produce the high frequencies of the right motor, nor can the right motor produce the high forces of the left motor." Both are rigidly coupled through the body, so "players don't experience the vibrations fully independently". | same page, "Using the vibration motors" |
| The trigger motors are identical and not rigidly connected, so players feel them independently; they "help them to convey more specific information than the motors in the gamepad body can". | same page, "Using the impulse triggers" |
| GDK `GameInputRumbleParams` and `XINPUT_VIBRATION_EX` model the same four motors (low frequency, high frequency, left trigger, right trigger), each 0-1 or 0-65535. | [GameInputRumbleParams](https://learn.microsoft.com/en-us/gaming/gdk/docs/reference/input/gameinput/structs/gameinputrumbleparams), [XINPUT_VIBRATION_EX](https://learn.microsoft.com/en-us/gaming/gdk/docs/reference/input/xinputongameinput/structs/xinput_vibration_ex) |

**Not documented by Microsoft (searched, not found):** the motor type, the spin-up and stop times, a minimum level below which a motor doesn't turn, or how the percentage maps to drive voltage. No public measurement of Xbox rumble latency was found either (search 2026-10-18). Everything about those below is inferred from generic ERM physics.

### 2.2 ERM physics (primary: motor manufacturer and haptics vendor)

That the Xbox body motors are ERMs (a DC motor spinning an off-centre mass) is the common reading of Microsoft's "large motors" and of every teardown, but no Microsoft document says so: **unverified, but very likely**.

| Claim | Source |
|---|---|
| Motor speed (and so vibration frequency) is proportional to DC voltage; "vibration amplitude will all increase as with a square", because the centrifugal force is `F0 = m·r·ω²`. | Precision Microdrives (PMD), [AB-004 Understanding ERM vibration motor characteristics](https://www.precisionmicrodrives.com/ab-004) |
| ERMs have a "start voltage" that "must be observed in order to guarantee that the vibration motor will start every time". | same |
| Example datasheet values at rated voltage with the test load: 8.7 mm motor 307-103: max start voltage 1.2 V of 3 V rated (40 %), lag 8 ms, rise 28 ms, stop 49 ms. 10 mm motor 310-118: max start voltage 2.3 V of 3 V (77 %), lag 41 ms, rise 96 ms, stop 128 ms. | PMD datasheets [307-103](https://precisionmicrodrives.com/cdn/catalog_product/9dc0bf59-6344-4980-8545-d6e9d603a90d/307-103.pdf), [310-118](https://precisionmicrodrives.com/cdn/catalog_product/a28a1e83-edad-45e1-bd6f-afa9c5fef1d4/310-118.pdf) |
| Spin-up can be shortened by **overdrive** (drive above rated voltage until near target amplitude) and spin-down by **active braking** (reverse polarity). | PMD, [AB-004](https://www.precisionmicrodrives.com/ab-004) (braking) and [new testing for the Precision Haptic ERMs](https://www.precisionmicrodrives.com/new-testing-for-the-precision-haptic-erms) (overdrive) |
| Immersion's ERM patent: with a 40 ms rated rise time, "for the first 40 ms the haptic effect is less than maximum"; overdrive gives "a faster response time (spool up and spool down)". | Immersion Corp., [US 8791799 B2](https://patents.google.com/patent/US8791799B2/en) |

**Inferred for the Xbox pad:**
- A bigger mass spins up and down more slowly (compare the two PMD motors). The heavy motor will be the slow one; tens to over a hundred milliseconds to reach speed and to stop are typical for ERMs, and a pad's heavy motor is larger than these coin and cylinder parts.
- If the firmware maps the percentage roughly linearly to drive voltage, then 30 % gives about 30 % of top speed and only ~9 % of top force, at a low, wobbly frequency. Low heavy-motor commands are both disproportionately weak and the "wrong" frequency, and some may sit below the start voltage. **Unverified**: the firmware may add a floor or a start kick.
- The pad has no braking path through XInput or Windows.Gaming.Input (the API takes a magnitude only), so "stop" means sending 0 and letting the mass coast for its stop time.
- A heavy-motor modulation faster than the motor's rise plus stop time is smoothed into a steady level. The code already says so for lockup ("the heavy motor can't spin up and down fast enough for more" than ~7 Hz, `src/inc/RumbleCore.h` L572-573), but the off-road and rough waves still modulate the heavy motor at 8-22 Hz (§5).

### 2.3 Resolution of the command (primary code, plus secondary drivers)

| Claim | Source | Status |
|---|---|---|
| Xbox One pads over HID take each motor as a magnitude of 0..100: SDL scales the 16-bit value with `/ 655` ("Magnitude is 1..100 so scale the 16-bit input here"). | [SDL `SDL_hidapi_xboxone.c` L597-599, L613-615 @ 6331d35](https://github.com/libsdl-org/SDL/blob/6331d35c41d08cb3fca4ff5da0a20e0e211e7e3c/src/joystick/hidapi/SDL_hidapi_xboxone.c#L597-L615) | secondary (SDL is not Microsoft) |
| Linux `xpad` sends `strong / 512` and `weak / 512` (0..127) in the GIP rumble packet. | [linux `drivers/input/joystick/xpad.c` L1600-1609 @ 32c52ec](https://github.com/torvalds/linux/blob/32c52ec87d6245ee2d12ed5dd509e40062939b50/drivers/input/joystick/xpad.c#L1600-L1609) | secondary; disagrees with SDL on the top value |

Either way the pad works in roughly 1 % steps, which matches the mod's `RumbleRoundToPercent` (`src/inc/RumbleCore.h` L705-707). A 1 % heavy-motor engine hum is one step above off.

### 2.4 Perception (primary: psychophysics papers)

| Claim | Source |
|---|---|
| Four channels mediate vibrotactile perception from ~0.4 to over 500 Hz, each covering part of the threshold-frequency curve, and suprathreshold stimuli usually excite several channels at once. | Bolanowski, Gescheider, Verrillo, Checkosky 1988, *Four channels mediate the mechanical aspects of touch*, JASA 84(5), [doi:10.1121/1.397184](https://doi.org/10.1121/1.397184) |
| A background vibration raises the detection threshold of a short test vibration (masking); masking is greatest near the masker's onset and offset, and the same holds for a 20 Hz (non-Pacinian) and a 250 Hz (Pacinian) test. | Gescheider, Bolanowski, Verrillo 1989, JASA 85(5), [doi:10.1121/1.397858](https://doi.org/10.1121/1.397858) |
| "Threshold amplitude for vibration is elevated if testing is preceded by extended exposure to a vibratory adapting stimulus" (adaptation). | Hollins, Delemos, Goble 1991, Percept. Psychophys. 49(1), [doi:10.3758/bf03211612](https://doi.org/10.3758/bf03211612) |
| Vibrotactile sensitivity falls with age, faster after 65 and fastest in the Pacinian channel. | Gescheider et al. 1994, Somatosens. Mot. Res. 11(4), [doi:10.3109/08990229409028878](https://doi.org/10.3109/08990229409028878) |

**Inferred:** a constant background layer, even a faint one, costs contrast twice: it masks the short events that ride on it and it adapts the hand so the next event feels weaker. The mod's ducking (`RUMBLE_DUCK_LEVEL` 0.3) and fatigue fade (to 0.6) soften this but never remove the layer. The age result is one more reason the strength sliders matter.

---

## 3. Platform and engine guidance

| Source | What it says | Status |
|---|---|---|
| **Xbox Accessibility Guideline 110, Haptic feedback** | Haptics are "always additional, never sole" and "always configurable": players can turn them off and adjust intensity "across a wide range (from off to maximum)". No guidance on frequency, duration or continuous vibration. ([XAG 110](https://devdocs.xbox.com/build/game-principles/accessibility/xag-deep-dives/xag-110-haptic-feedback)) | primary |
| **Apple HIG, Playing haptics** | "Use haptics consistently ... build a clear, causal relationship between each haptic and the action that causes it"; a haptic that doesn't "can be confusing and seem gratuitous". "**Avoid overusing haptics.** Sometimes a haptic can feel just right when it happens occasionally, but become tiresome when it plays frequently." "Often, the best haptic experience is one that people may not be conscious of, but miss when it's turned off." Prefer "short haptics that complement discrete events"; long-running ones "can dilute the meaning of the feedback". Match "the intensity and sharpness of a haptic with the intensity and sharpness of the animation". "Make haptics optional." ([Playing haptics](https://developer.apple.com/design/human-interface-guidelines/playing-haptics)) | primary (Apple; written for all its platforms, game controllers included) |
| **Apple, custom haptics** | Two building blocks, *transient* (taps, impulses) and *continuous*, each with *intensity* and *sharpness* (soft/organic vs crisp/mechanical). (same page, "Custom haptics") | primary |
| **Microsoft ATG GamepadVibration sample** | Its "Flat Tire" trigger effect is 33 ms at 0.8 then off; "Heartbeat" is 25 ms at 0.2; "Footsteps" 25 ms at 0.3; "Gun with Recoil" drives both body motors at 1.0 for one 90 ms step and then 0. Every pattern is short pulses separated by full silence, none is a low constant. ([GamepadVibrationUWP.cpp L27-76, L355-390 @ ff629a6](https://github.com/microsoft/Xbox-ATG-Samples/blob/ff629a6e4876e38fe8761ead116a0e53f634ca67/UWPSamples/System/GamepadVibrationUWP/GamepadVibrationUWP.cpp#L27-L76)) | primary (Microsoft sample code; a demo, not a design rule) |
| **Unreal Engine, Force Feedback** | An effect has channels, each routed to any of left-large, left-small, right-large, right-small, with an intensity curve over time; "Values above 0.0 cause vibration". ([Force Feedback in Unreal Engine](https://dev.epicgames.com/documentation/en-us/unreal-engine/force-feedback-in-unreal-engine)) | primary |
| **Unity Input System** | `SetMotorSpeeds(low, high)`; "In most common gamepads, the left motor emits a low-frequency rumble, and the right motor emits a high-frequency rumble." ([Gamepad](https://docs.unity3d.com/Packages/com.unity.inputsystem@1.11/manual/Gamepad.html)) | primary |
| **SDL** | `SDL_RumbleGamepad(gamepad, low_frequency_rumble, high_frequency_rumble, duration_ms)`: left = low frequency, right = high frequency, each 0-0xFFFF, with a duration. ([SDL3 wiki](https://wiki.libsdl.org/SDL3/SDL_RumbleGamepad)) | primary (SDL's own API) |
| **Steam Input** | `TriggerVibrationExtended` takes left, right and the two Impulse Trigger motors; the Steam Controller and Deck "emulate traditional rumble using their haptics". No design guidance. ([ISteamInput](https://partner.steamgames.com/doc/api/isteaminput)) | primary |
| **Game Accessibility Guidelines** (industry group) | Always offer an off switch, a fine-grained strength slider, and independent control of each haptic type, "like separate volume sliders"; haptics "can cause discomfort, pain, and even injury" (RSI, carpal tunnel). ([Include toggle/slider for any haptics](https://gameaccessibilityguidelines.com/include-toggle-slider-for-any-haptics/)) | secondary (not a platform holder) |
| **Sony DualSense** | Public material only describes the feel ("the slow grittiness of driving a car through mud"); Sony's haptics design guidance is behind the developer NDA. ([Introducing DualSense](https://blog.playstation.com/2020/04/07/introducing-dualsense-the-new-wireless-game-controller-for-playstation-5/)) | primary but thin; DualSense uses voice-coil actuators, so its lessons on frequency don't carry over to ERMs |

No GDC talk or postmortem specifically on racing-game rumble design was found in public (GDC Vault search terms "haptics", "rumble", racing studio names, 2026-10-18). The Astro's Playroom DualSense talk exists but is about voice-coil haptics.

---

## 4. Racing games

### 4.1 Forza Motorsport (Turn 10)

Dan Greenawalt, Turn 10 creative director, quoted in GamesRadar (2013, [What's next? Why you should give a damn about the Xbox One's Impulse Triggers](https://www.gamesradar.com/whats-next-why-you-should-give-damn-about-xbox-ones-impulse-triggers/)):

> "The rumble found in the controller chassis itself is used to convey feedback like engine RPM, suspension bump, collisions, and so on. The triggers handle tire slip exclusively (one trigger communicates the effects of throttle on slip, the other of braking on slip). ... The subtlety of the Impulse Trigger rumble means that alert drivers can feel a loss of traction coming early and can respond as needed to keep the car under control."

Shacknews quotes him on the brake trigger: "you feel the ABS. You can feel the tires lock up while you're braking" ([How Forza Motorsport 5 uses Xbox One's impulse triggers](https://www.shacknews.com/article/81340/how-forza-motorsport-5-uses-xbox-ones-impulse-triggers)).

Status: developer quoted by name about his own game (treated as primary for intent); 2013 launch-era statements, the final tune is not documented. Forza's in-game "Vibration Scale" sliders exist (community guides), but no official description of per-effect levels was found.

Takeaways: tyre slip belongs on the triggers; the chassis motors carry engine, bumps and collisions. Note that Forza **does** put engine RPM on the chassis motors, so "no engine at all" is not the only defensible choice; the point is which motor and how loud.

### 4.2 Gran Turismo 7, EA Sports WRC (PS5)

- Polyphony: "When the tires lock, or when the front tires start sliding in a corner and the car understeers, a vibration frequency matching the situation will be conveyed" ([gran-turismo.com, State of Play news](https://www.gran-turismo.com/us/news/00_1796083)). Primary, but DualSense voice coils, not ERMs.
- Codemasters (EA Sports WRC): the DualSense "utilizes data from physics and audio", with "directional information related to collisions with the environment, suspension and tyres", and the adaptive triggers give "the feeling of loss of traction" ([PlayStation Blog, 2023-10-30](https://blog.playstation.com/2023/10/30/how-ea-sports-wrc-brings-realism-to-rally-driving-on-ps5-out-nov-3/)). Primary, same caveat.
- Codemasters F1 games expose separate sliders for "On Track Effects" (surface bumps), "Rumble Strip Effects" (kerbs) and "Off Track Effects" (grass, gravel); community guides commonly turn Off Track down ([briankoponen.com F1 24 settings](https://www.briankoponen.com/f1-24-thrustmaster-tx-t300-settings/)). Secondary: the slider names are real, the advice is community preference.

Takeaway: all of them separate surface, kerb and off-road layers so the player can balance them, and all put traction on the triggers when there are triggers.

### 4.3 Need for Speed Underground 2 on GameCube (the console reference)

From this repo's own reversing (`docs/research/gc-rumble.md`, GC `Speed.elf`, primary code):
- The GC motor is on only above level 60/255, so weak inputs are silent: Road Noise at its low input (level 25) is "off", Impact at its minimum scale is on for ~1 frame (`gc-rumble.md` §3.2). **On smooth road at low speed the console game is effectively silent.**
- EngineRev plays **only during the start-line countdown** (§4.2, race stage 3).
- Gear shifts don't rumble at all; only a gear *grind* does (§8).
- Impacts and bottoming out share the Small envelope (sharp hit, 70 ms to 80/255, tail to 0 at 0.8 s); the Big envelope is built but unused (§3).
- Any one type firing for 10 s is muted for 4 s (§5.3).

Takeaway: the original game is event-led with silence between events; constant layers effectively didn't exist.

### 4.4 Other open-source code (secondary)

| Project | What it does | Source |
|---|---|---|
| SuperTuxKart | Crash rumble only as an event: both motors, 200 ms, strength `2^(speed/15) − 1`, at most every 0.2 s; explosions on the high-frequency motor only, 0.8 for 500 ms. No continuous textures. | [local_player_controller.cpp L476-490](https://github.com/supertuxkart/stk-code/blob/2997f192e6876047909d909498dbb4810e5dbb8d/src/karts/controller/local_player_controller.cpp#L476-L490), [attachment.cpp L313-318](https://github.com/supertuxkart/stk-code/blob/2997f192e6876047909d909498dbb4810e5dbb8d/src/items/attachment.cpp#L313-L318) @ 2997f19 |
| PCSX2 (DualShock 2) | The PS2 small motor "is either on full power or zero power, it has no variable speed"; only the large motor has a 0-255 level. PCSX2 exposes separate large and small motor scale settings. | [PadDualshock2.cpp L238-258 @ 091ab68](https://github.com/PCSX2/pcsx2/blob/091ab68708a555198d80a7216965481c7ddd0d98/pcsx2/SIO/Pad/PadDualshock2.cpp#L238-L258) |

The PS2 point matters for this repo: the MW fork's wave data and the "left low / left high / right low / right high" channels came from a pad whose small motor was binary, so the console tunes never relied on a graded small motor and leaned on the large one. On an Xbox pad both motors are graded, and the light one is the better place for graded texture.

SimHub and similar telemetry-to-pad tools are closed source; no open-source racing telemetry rumble project of note was found (`gh search repos`, 2026-10-18).

### 4.5 Principles the sources support

| Principle | Support |
|---|---|
| Reserve strong, low-frequency output for big events, so they keep their contrast | Microsoft's motor description (§2.1), masking and adaptation (§2.4), Apple "avoid overusing", GC silence between events (§4.3) |
| No constant background rumble, or keep it on the subtle motor and clearly optional | Apple (short haptics for discrete events, avoid long-running ones), adaptation (§2.4), GC road noise silent at low input; Forza keeps RPM on the body motors (counter-example on *whether*, not on *how loud*) |
| Short, sharp envelopes; a strong onset, then silence | Apple transient events, ATG sample (25-90 ms pulses, full off between), GC Small envelope, ERM overdrive (§2.2) |
| Textures that need rhythm go to the fast motor; the slow motor can't follow fast modulation | ERM rise and stop times (§2.2), PMD and Immersion |
| Traction on the triggers when present | Forza (§4.1), GT7 and WRC on DualSense (§4.2), ATG "Flat Tire" |
| Layering by priority, strongest wins, never sum | GC slot rules (`gc-rumble.md` §2.2); the mod already does max-mixing |
| Separate, wide-range user controls, per effect type | XAG 110, Game Accessibility Guidelines, F1 sliders |

---

## 5. What the mod plays today (concrete)

Levels are the motor percentages after the core's own scales, at `Intensity`, `LeftMotorScale`, `RightMotorScale` and every category at 1.0 (the shipped `data/NFSU2_Rumble.ini`). "Fatigued" is after the fatigue fade has reached its floor: a texture that runs 8 s or more without 2.5 s of quiet plays at 0.6 (`RUMBLE_FATIGUE_*`, `RumbleCore.h` L147-150). The mixer takes the max per motor across pulses and textures, then ducks textures to 30 % under an impact pulse (L345-393). Output is rounded to whole percent (L705-707).

### 5.1 Pulses

| Effect | Trigger | Heavy (left) | Light (right) | Code |
|---|---|---|---|---|
| Impact | collision input 2..11 or speed drop > 4 m/s → strength 0.25-1 | **Big** envelope × strength, only if strength > 0.4: 100 % hold 150 ms, 47 % at 200 ms, linear to 0 at **1.2 s** | Small envelope × strength: 100 % → 78 % at 50 ms → 31 % at 70 ms → 0 at 0.8 s | `RumbleCore.h` L180-181, L486-491; `RumbleDetectors.h` L98-130 |
| Landing | load spike ≥ 0.5 → strength 0.5-1 | Big × strength (always, since > 0.4) | Small × strength | L492-496; `RumbleDetectors.h` L153-182 |
| Bump (load spike) | load rise 0.2-2.0 over the running level → bumpStrength 0.05-0.5 | `BumpPoints` × 0.8 × (0.35 + 0.65·bs) = **30-54 %**, 40 ms full, 0 at 120 ms | same × 0.5 = 19-34 % | L189, L497-501 |
| Kerb knock | ROUGH_ROAD under either axle, every 1.4 m (70-150 ms) | bumpStrength 0.2-0.8 by speed → **38-70 %** per knock; at 70-150 ms spacing the 120 ms knock overlaps itself, so the heavy motor never stops on a strip | 24-43 % | `RumbleDetectors.h` L189-230 |
| NOS kick | NOS engage edge | 100 % → 50 % over 0.5 s, then cut | 30 % → 15 % | L450, L502 |
| Gear knock (preset) | any gear change | low 30 → 18 % over 0.10 s; **medium (default) 55 → 33 % over 0.12 s**; strong 90 → 54 % over 0.16 s; max 100 → 80 % over 0.22 s | low 0; medium 15 → 9 %; strong 45 → 27 %; max 100 → 80 % | L160-166, L452, L503 |
| Shift cue Perfect | drag, bonus > 0.5 | 0 | two 70 ms taps at 40 % | L183, L504-506 |
| Shift cue Miss | drag, gear grind edge | 35 % → 25 % over 150 ms | 50 % → 35 % | L184, L507-511 |

Big-envelope tail, worked out: at strength 0.5 the heavy motor is at 23.5 % at 0.2 s and stays under 20 % from 0.35 s to 1.2 s, **0.85 s of low-level heavy rumble after every medium hit or landing**. At full strength it is still under 20 % for the last 0.43 s.

### 5.2 Textures (continuous)

| Effect | When | Heavy (left) | Light (right) | Code |
|---|---|---|---|---|
| **Engine** | whenever the engine turns, also in the countdown | **1.5 % (≤ 30 % of the rev range) → 10 % (≥ 90 %); fatigued 0.9-6 %** | 1 → 7 %; fatigued 0.6-4.2 % | L257-262, L536-544 |
| **Road baseline** (tarmac, kerb class) | moving; fades in 0 → 5 m/s | offset 0.03 → 0.08 by 13.9 m/s, × 0.4 = **1.2-3.2 %; fatigued ~0.7-1.9 %** | 0.05 → 0.15 + 0.02 at 25 Hz, × 0.4 = 2-6.8 %; fatigued 1.2-4.1 % | `RumbleSurfaces.h` L84-92; `RumbleCore.h` L248-249, L522-532 |
| Off-road (dirt, gravel, grass, plants) | wheel on the class, by speed to 30 m/s | sine **8 → 14 Hz**, up to 0.35 + 0.30 → **26 %** | 18 → 32 Hz, up to 26 % | `RumbleSurfaces.h` L94-98 |
| Rough (cobbles, stairs, wood, grates) | same | sine **12 → 22 Hz**, up to **18 %** | 25 → 45 Hz, up to 24 % | L100-104 |
| Water | same | sine 3 → 5 Hz, up to 20 % | baseline | L106 |
| Scrape | sliding contact > 1 m/s | 0-**10 %** | 0-40 % | L436-444 |
| NOS sustain | while burning | **15 %; fatigued 9 %** | 30 %; fatigued 18 % | L451 |
| Lockup | braking slip ≥ 3 m/s above 3 m/s speed | (15-40 %) × square 1 / 0.3 at **7 Hz**: alternates e.g. 20 % / 6 % | 25-60 % | L572-577 |
| Wheelspin | throttle slip ≥ 3 m/s | 0-**10 %** | 15-45 % | L579 |
| Slide | lateral skid ≥ 2 m/s | 0 (every surface's skid table is empty) | 5-20 % | L581-594; `RumbleSurfaces.h` L88-107 (`{}, 0`) |
| Triggers (WGI path only) | LT lockup 12 Hz pulses 20-60 %; RT spin 11 Hz grain 15-50 %, slide 10-30 %, NOS 12 %, shift knock, cues; all × pedal gain | | | L611-656 |

### 5.3 What that adds up to on the heavy motor

- **On plain tarmac, moving, the heavy motor is never at 0.** It plays max(engine, baseline): about 1-2 % cruising at mid revs, rising to ~6-10 % near the redline (6 % once fatigued). The light motor plays 2-7 %.
- Every routine event adds more heavy-motor time at low-to-mid levels: each road bump 30-54 % for ~120 ms (shorter than an ERM's typical rise plus stop), each impact or landing a ~1 s heavy tail under 25 %, each gear change 33-55 % for 120 ms, NOS a 9-15 % sustain, slip 0-10 % heavy, scrapes 0-10 % heavy.
- The off-road and rough waves ask the heavy motor for 8-22 Hz sines, which it can't follow (§2.2); they come out as a steady heavy hum at the wave's average.
- **`LeftMotorScale` can't fix this.** It scales every heavy output linearly (`RumbleMixer::Resolve`, L382-387), so turning it down to kill the hum also weakens impacts, landings and NOS, the effects that should own the heavy motor.

This matches the complaint closely. It also follows from the spec's user stories 7 and 15 ("a faint road baseline", "engine texture that follows RPM faintly", `.scratch/ug2-rumble/spec.md` L23, L31): "faint" was implemented as "a small value on both motors", which on the heavy ERM is the least effective way to be faint.

What the mod already does well, by the same sources: max-mixing instead of summing; ducking textures under impacts; a fatigue fade (GC had a hard mute); heavy motor only for impacts above 0.4; the Forza trigger layout with pedal gain; Intensity, per-motor and per-category sliders with a 0-2 range (XAG 110); silence in menus, pause and replay.

---

## 6. Gaps and follow-ups

- **Per-pad minimum levels are unmeasured.** No source gives the lowest percentage at which an Xbox One or Series pad's heavy or light motor reliably spins and is felt. Measure it on the user's pad: step each motor from 0 to 40 % in 2 % steps, 1 s on and 1 s off, and note the first level that is clearly felt and the first that feels like a clean vibration rather than a wobble. A small test hook (or a host-side tool calling `XInputSetState`) would do; it doesn't need the game.
- **Spin-up and stop times of the heavy motor** are also unmeasured; a phone accelerometer taped to the pad can record them. They decide the shortest useful heavy pulse and the fastest heavy modulation.
- **Telemetry.** `Telemetry = 1` already logs the levels sent per tick. Running the existing CSVs in the game folder through a script that reports the share of driving time each motor spends at 1-10 % would turn §5.3 from a reading of the code into a measurement. Not done here (outside this repo).
- **Firmware percent mapping** (linear duty, a floor, a start kick) is unknown; the curve recommendation below assumes linear and must be checked by ear.

---

## 7. Implications for this mod

Prioritised. Each item names the code or ini it touches, what to change, why, and its source. Starting numbers marked **(tune)** are hypotheses for the first live test, not sourced values.

### P1. Take the heavy motor out of every continuous texture

| Effect | Change | Where |
|---|---|---|
| Engine | `RUMBLE_ENGINE_IDLE[0]` and `RUMBLE_ENGINE_TOP[0]` → 0. Keep the engine on the light motor only, and make it grow only near the top of the rev range (a rev-limiter / shift-point buzz), silent at idle and cruise. Optionally keep the current idle hum in the countdown only, as the GC does. | `RumbleCore.h` L257-262, L536-544 |
| Road baseline | Heavy channel of `RUMBLE_BASELINE_HEAVY` → `RUMBLE_NO_WAVE` for tarmac and kerb. On the light motor either raise it to at least the light motor's minimum level (P2) or drop it on tarmac; a value below the light motor's floor is felt by nobody but still costs a call. | `RumbleSurfaces.h` L84-92 |
| NOS sustain | heavy 0.15 → 0; light 0.30 can stay. The kick (100 → 50 % heavy) already says "NOS". | `RumbleCore.h` L451 |
| Wheelspin | heavy `0.1 * spin` → 0. On the trigger path, also consider dropping the main-motor spin texture altogether, since RT carries it. | L579 |
| Scrape | heavy `0.1 * level` → 0, or heavy only above a high scrape level and then at ≥ the heavy minimum. | L444 |
| Lockup | drop the 7 Hz heavy stutter; keep the light-motor buzz. On the trigger path LT already plays the ABS pulses. | L572-577 |

Why: these are the layers that keep the heavy motor at 1-15 % (§5.3). A low ERM command is weak (force ∝ speed²) and may sit under the start voltage (§2.2, PMD); a constant layer masks and adapts the hand to the events (§2.4); Microsoft describes the right motor as the "gentler, more subtle" one (§2.1); Turn 10 puts tyre slip on the triggers (§4.1); Apple says avoid overuse and long-running haptics (§3); the GC game is silent on smooth road (§4.3). Spec stories 7 and 15 stay satisfied: a faint road and engine feel, on the motor that can be faint.

### P2. Add a per-motor minimum effective level

At the output (`RumbleMixer::ToMotor` / `Resolve`, `RumbleCore.h` L375-393), map each motor's mixed value `v` (0-1) to `0` if `v < ε`, else `min + (1 − min) · v`. New ini keys, e.g. `LeftMotorMin` and `RightMotorMin`, applied before `Intensity` so the slider still reaches 0. Start at heavy ~0.20 and light ~0.08 **(tune)**, then set from the measurement in §6. `ε` is the "this effect really is off" cut, e.g. 0.02 **(tune)**.

Why: the heavy motor should be either clearly on or off, never in its wobble range. This is the code-side form of the ERM start voltage (PMD datasheets: 40-77 % of rated for the two examples, §2.2) and the reason the GC used an on-threshold of 60/255 (`gc-rumble.md` §5.4). Pad-to-pad variation is expected (PMD: performance "can vary slightly, even between models of the same batch"), which is why it should be a setting.

### P3. Heavy-motor envelopes: kick, hold, cut

- **Big envelope** (`BigRumblePoints`, L181): replace the 1 s tail with a short one, e.g. `{0, 255} {0.12, 255} {0.20, 140} {0.30, 0}` **(tune)**. The motor's own coast-down adds a natural tail of roughly its stop time (§2.2), so a long commanded tail is mostly felt as low-level mush. Applies to impacts and landings.
- **Every heavy pulse should start at full drive** for ~30-50 ms **(tune)** before settling to its strength, so the mass reaches speed before the event is over: the overdrive idea from PMD and Immersion (§2.2), and the shape of the GC Small envelope and of the ATG recoil (full, then off).
- **End heavy pulses with a cut, not a ramp into the floor.** With P2 in place, a ramp below `min` is skipped anyway.
- Leave the light motor's Small envelope as it is: the light motor is the faster one, and its 0.8 s tail is the GC impact shape (§4.3).

Why: short, sharp, then silence (Apple transient events, ATG sample, GC envelopes); a 40-120 ms heavy pulse at 30-55 % may never reach speed on a heavy ERM (Immersion: "for the first 40 ms the haptic effect is less than maximum" even on a small one).

### P4. Bumps and kerbs: rhythm on the light motor, weight on the heavy one only when it counts

- **Load-spike bumps** (`StartEvents`, L497-501): lead with the light motor (`BumpRight` at the current 0.8 instead of 0.5). Play the heavy knock only above a bump strength of ~0.3 **(tune)**, and then at ≥ the heavy minimum with a ≥ 80 ms full hold **(tune)**. Small road bumps happen often; making each one a 30-54 % heavy knock for 120 ms is a large share of the "mushy heavy" time.
- **Kerbs** (`RumbleDetectKerb`, `RumbleDetectors.h` L207-230): play the knock rhythm on the light motor, which can follow 7-14 knocks a second. If the heavy motor plays at all on a strip, give it one steady level above its minimum for as long as the car is on the strip, instead of overlapping 120 ms knocks it can't separate.

Why: the light motor is the one fast enough for rhythm (§2.2); kerbs and bumps are the "on track" and "rumble strip" layers that F1 lets players balance separately (§4.2).

### P5. Off-road and rough: no fast sines on the heavy motor

In `RumbleUG2SurfaceWaves` (`RumbleSurfaces.h` L94-106), give the heavy channel of off-road and rough a steady, speed-scaled offset with no wave (amplitude 0), starting at or above the heavy minimum once the car is moving, and keep the 18-45 Hz grain on the light channel. Consider rough (cobbles, wood, grates) light-motor-only: a fine rattle, not a heavy roll. Water's 3-5 Hz heavy wave is slow enough to keep.

Why: an 8-22 Hz modulation on the heavy ERM is smoothed into its average by the rise and stop times (§2.2); the code already applies this reasoning to lockup (L572-573).

### P6. Gear knock: lighter by default

Change the medium preset (`RumbleShiftFeels[kShiftMedium]`, L163) from heavy 0.55 / light 0.15 to light-led, e.g. heavy 0 / light 0.5, trigger 0.6 **(tune)**; keep heavy in Strong and Max for players who want the shove, and lift `low`'s heavy 0.3 (which may not even spin up in 0.1 s) to 0. On the trigger path the RT knock already carries the shift.

Why: the GC plays nothing on a normal shift (§4.3); a shift is a frequent event, so making it heavy spends the contrast impacts need; a 120 ms heavy ramp from 55 % sits in the spin-up window (§2.2).

### P7. Keep and extend the controls

- Keep `Intensity`, the motor scales and the categories (XAG 110 wants off-to-max; already 0-2).
- Add independent switches or strengths for the two "ambient" layers that players disagree on most, e.g. `Engine` and `RoadBaseline` (0-2), so the Car and Surface categories don't have to be cut to silence them. Game Accessibility Guidelines asks for per-type control "like separate volume sliders"; F1 does the same with on-track, kerb and off-track (§3, §4.2). This doesn't conflict with ADR 0001: `Enabled` stays the only on/off switch for the mod.
- Document in the ini that `LeftMotorScale` scales impacts too, and point to the new minimum keys for "mushy" pads.

### P8. Optional: a perceptual curve

If the measurement in §6 shows force rising much faster than the percentage (the ERM ω² law, §2.2), remap the 0-1 value above `min` with an exponent below 1 (e.g. `v^0.6`, **(tune)**) so mid-strength events are not disproportionately weak. Do this only after P1-P2: on the current tune it would make the constant layers louder.

### What not to change

- Max-mixing, ducking and the fatigue fade: consistent with the GC slot rules and the masking evidence; with P1 they matter less, but they do no harm.
- The heavy motor only for impacts above 0.4, the NOS kick shape, the trigger layout (Forza) and the pedal gain on the triggers.
