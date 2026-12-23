# NFSU2 Rumble

Controller rumble for Need for Speed: Underground 2 on PC. Hits, kerbs, landings, gear shifts, NOS, wheelspin, off-road. On Xbox One and Series pads the triggers rumble too.

**[Download the latest release](https://github.com/shaneomac1337/nfsu2-rumble/releases/latest)**

## Why this exists

The PC version of UG2 never vibrates a gamepad. Its only feedback code is for old DirectInput force-feedback wheels, and with XtendedInput installed even that never finds a device. So you play the whole game with a dead pad in your hands.

This mod fixes that. It reads your car every frame, works out what just happened, and plays it on the pad. It sits next to XtendedInput and the Widescreen Fix and doesn't touch your input at all.

## What it feels like

I spent a while tuning this on a real pad until it felt right. The main idea: the big heavy motor only plays things that should hit you, and everything that runs for a long time goes on the small light motor. That way your hands don't go numb after five minutes, and a wall still feels like a wall.

**Hits.** Walls, cars and objects give you a short heavy punch, then a light rattle as the car settles. A light tap on another car only rattles; you need a proper hit for the punch. Grinding along a barrier is a buzz on the light motor, so scraping feels different from crashing.

**The road.** Kerbs and rumble strips tick the light motor, wheel by wheel, so you get that front-then-rear double knock. Jumps land with the same punch as a hit, sized by how hard you came down. Driving straight on tarmac plays nothing at all, gas or no gas. Dirt, grass and gravel roll heavy and get heavier with speed. Water drags. Cobbles and grates rattle fast and light.

**Tyres.** This is the main one. When you turn in and the car leans its weight onto the outside tyres, the light motor starts to hum, faint in a gentle bend and stronger the harder you corner. Straighten up and it eases away. Every surface has its own grain, so you can tell plain road from wet road, concrete, metal plates or a kerb just from how the corner feels. Lock the brakes and it buzzes. Spin the wheels off the line and it whirrs. Drifting builds a light hiss that grows as you slide further.

**The car.** The engine stays out of it while you drive, so holding it flat out on a straight is calm. Each gear change is a crisp little tick (you can make it a big thud in the ini if you like that). NOS kicks hard when it fires, then hums lightly while it burns. Near the top of the revs there's a light buzz that says "shift now". Drag races are all straight, so they get their own feel: the engine hums the whole run, building with the revs and dropping at each shift, every gear change is a proper thud on the heavy motor, and a Perfect Shift or a Missed Shift gets its own cue. The "shift now" buzz is off there.

**When it's quiet.** A stopped car is silent. Menus, the garage, replays, the pre-race fly-by and pause are silent. During the countdown you feel the engine idling on the grid. Alt-tab and it stops instantly.

A couple of things happen in the background so it stays readable. A hit briefly pushes the other effects down so you feel the hit clearly. Anything that keeps running for a few seconds slowly fades a bit, then comes back after a short break.

## Trigger rumble

On Xbox One and Series pads (Windows 10 or later) the triggers join in. LT shudders when you lock the brakes. RT buzzes with wheelspin, power slides and NOS, and ticks on gear shifts. The stronger you press the pedal, the stronger it gets.

Windows can only send trigger rumble to every connected gamepad at once, not to one of them. So by default the triggers only turn on when exactly one Xbox pad is plugged in and Steam's virtual pad isn't running. With two pads, or through Steam Input, you get normal rumble on the motors instead. You can force triggers always on or off in the ini.

## What you need

- **The game:** `SPEED2.EXE`, PC v1.2 US. SHA-256 `f9dd86c054878ce6276beb07c1fd61874f7a1e4bf1f241b084c65b73e24168a7`.
- **[NFSU-XtendedInput](https://github.com/xan1242/NFSU-XtendedInput) 2.7** and the **[NFSU2 Widescreen Fix](https://github.com/ThirteenAG/WidescreenFixesPack)**. That's the setup I built and tested it on. Without XtendedInput it should still work with any XInput pad, but I haven't tested that much.
- **Windows 8 or later.** Trigger rumble needs Windows 10 or later.

If your exe is a different version, or another mod already patched the same spot, the mod just does nothing, writes one line to its log saying why, and the game runs normally. No popups.

## Install

1. Install XtendedInput 2.7 and the Widescreen Fix the usual way. Between them they give you an ASI loader and a `scripts` folder.
2. Copy `NFSU2_Rumble.asi` and `NFSU2_Rumble.ini` into `scripts`.
3. Start the game. `scripts\NFSU2_Rumble.log` should say `hooked: 0x406460 matches speed2.exe v1.2 US`.

That's it. To uninstall, delete the two files and the log. To turn rumble off but keep the files, set `Enabled = 0`.

The game's own "Feedback" option in the pause menu belongs to the old wheel code and does nothing for this mod, on or off. The ini is the only switch.

## Settings

Everything lives in the `[Rumble]` section of `NFSU2_Rumble.ini`. Change it, save, restart the game. If a key is missing or isn't a number, the default is used. Strengths go from 0.0 to 2.0.

| Key | Default | What it does |
|---|---|---|
| `Enabled` | 1 | 0 turns the mod off completely. Nothing gets hooked. |
| `Intensity` | 1.0 | Overall strength of everything. |
| `LeftMotorScale` | 1.0 | The heavy (left) motor: hits, landings, the NOS kick, the strong and max gear knocks, and the off-road and water roll. |
| `RightMotorScale` | 1.0 | The light (right) motor: everything else. |
| `SwapMotors` | 0 | 1 swaps the motors, for pads that have them the other way round. |
| `Impacts` | 1.0 | Hits and barrier scrapes. |
| `Surface` | 1.0 | Kerbs, bumps, landings, off-road, rough ground and water. |
| `Tyres` | 1.0 | The tyre feel in corners, lockup, wheelspin and slides. |
| `Car` | 1.0 | NOS, gear shifts, the redline buzz, the engine on the grid, and the drag shift cue. |
| `GearShift` | 2 | Gear change feel. 0 off, 1 a trigger tick only, 2 a light tick plus trigger, 3 adds the heavy motor, 4 everything at full. |
| `ImpulseTriggers` | 2 | Trigger rumble. 0 off, 1 always, 2 auto (only with exactly one Xbox pad). |
| `TriggerIntensity` | 1.0 | Strength of the trigger rumble. |
| `TriggerPedalScaling` | 1 | 1 makes the trigger rumble follow how far you press the pedal. 0 is full strength as soon as you touch it. |
| `Pad` | 0 | Which pad rumbles, 0 to 3. -1 follows whichever pad you used last. XtendedInput 2.7 reads pad 0, so leave it at 0 for one pad. |
| `Telemetry` | 0 | 1 writes a CSV log every frame, for tuning. See below. |

One thing worth knowing: very weak rumble is cut to nothing on purpose, because a motor barely spinning feels like mush, not rumble. So if you turn `Intensity` or a category way down, the weakest effects drop out first instead of getting blurry. If the tyre feel in gentle bends disappears when you lower `Intensity`, that's why.

## If something feels off

Check `scripts\NFSU2_Rumble.log` first. It's rewritten every start and says which settings were read, whether the game got hooked (and why not), and whether trigger rumble is on.

For anything more specific, set `Telemetry = 1`, drive the bit that feels wrong, and [open an issue](https://github.com/shaneomac1337/nfsu2-rumble/issues) with the newest `scripts\NFSU2_Rumble_telemetry_<date-time>.csv` attached. It has one row per frame: speed, revs, pedals, wheel loads, surfaces, slip, what the mod detected on that frame, and exactly what it sent to the pad. It grows fast, so turn it back off afterwards.

## Known limits

- **Player 1 only.** Split-screen player 2 gets no rumble.
- **Force-feedback wheels are left alone.** The game's own wheel code still runs, so a real wheel works like before. I haven't tested it together with NFSU2 Wheel Fix (`ffb.asi`).
- **Tuned on one pad.** The cut-off for weak rumble was measured on my pad. Other pads might start spinning a little earlier or later. If yours feels too buzzy or too quiet at the low end, open an issue and say which pad you have.

Not in the mod, because UG2 on PC gives no reliable signal for them: engine overheating in drag races (the GameCube version has it), the GameCube body-roll sway, and blown tyres or spike strips, which UG2 doesn't have anyway.

## Building it yourself

Open `src\NFSU2_Rumble.sln` in Visual Studio 2022 or later (v143, Win32), or run MSBuild with `-p:Configuration=Release -p:Platform=Win32`. The ASI ends up in `build\Release\`, and the build runs the tests too.

The build also makes `NFSU2_Rumble_Calibrate.exe`. It's a small console tool for finding where your pad's motors start to actually rumble, and it doesn't need the game. Run `NFSU2_Rumble_Calibrate.exe [pad]` with the pad in your hands. It plays the heavy motor, then the light one, from 2 % up to 40 % in 2 % steps, and prints each level as it goes. The level where a motor turns from a faint wobble into real rumble is its floor. The floors the mod uses are in `src\inc\RumbleCore.h`. Ctrl+C stops it and always switches the motors off.

How it all works, and why it's built the way it is, is written up in `docs/` (the research notes and the decision records).

## Credits

- Every UG2 address and function name the mod uses comes from **[troikoss/nfsu2-re](https://github.com/troikoss/nfsu2-re)** (MIT), commit `1087484`, mostly `OriginalSymbols.ld`. They're credited in the code and in `docs/research/`.
- The rumble core (mixer, envelopes, gear presets, trigger rumble and its auto mode, XInput output) started as a copy of the MW rumble fork, **[shaneomac1337/NFS-XtendedInput](https://github.com/shaneomac1337/NFS-XtendedInput)** @ `b5aa64c` (MIT), which is a fork of **[NFS-XtendedInput](https://github.com/xan1242/NFS-XtendedInput)** by xan1242 and Berkay Yiğit. The ini keys and defaults come from there too.
- The GameCube version of UG2 ships with symbols, and it's the reference for which moments rumble and how each pulse is shaped. Where this mod does it differently, `docs/research/gc-rumble.md` says so.
- Bundled libraries: [injector](https://github.com/thelink2012/injector), [mINI](https://github.com/metayeti/mINI), and [doctest](https://github.com/doctest/doctest) for the tests. Their licenses are next to them in `src/inc/`.
- Built with help from Claude Code.

MIT License. Copyright (c) 2026 Martin Penkava.
