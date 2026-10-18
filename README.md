# NFSU2 Rumble

Controller rumble for Need for Speed: Underground 2 on PC, with trigger rumble on Xbox One and Series pads.

The PC game never vibrates an XInput pad. Its only feedback path drives DirectInput force-feedback wheels, and with XtendedInput installed that path never finds a device. `NFSU2_Rumble.asi` reads the player's car every frame, works out what just happened (a hit, a kerb, a landing, a shift, NOS), and plays it on the pad. It runs next to XtendedInput and Widescreen Fix and doesn't touch input.

The rumble design, the `[Rumble]` keys and their defaults come from the [MW rumble fork of NFS-XtendedInput](https://github.com/shaneomac1337/NFS-XtendedInput). The GameCube build of UG2, which ships with symbols, is the reference for which moments rumble and how each pulse is shaped.

## Supported game

- `SPEED2.EXE`, PC v1.2 US, SHA-256 `f9dd86c054878ce6276beb07c1fd61874f7a1e4bf1f241b084c65b73e24168a7`.
- Built and meant to be played with [NFSU-XtendedInput](https://github.com/xan1242/NFSU-XtendedInput) 2.7 and the [NFSU2 Widescreen Fix](https://github.com/ThirteenAG/WidescreenFixesPack). Without XtendedInput it should still work (any XInput pad), but that setup gets less testing.

On any other exe, or if another mod already patched the same code, the mod hooks nothing, writes one line to its log saying why, and the game runs as normal. It never shows a message box.

## Install

1. Install XtendedInput 2.7 and Widescreen Fix as usual. Between them they put an ASI loader in the game folder and create a `scripts` folder.
2. Copy `NFSU2_Rumble.asi` and `NFSU2_Rumble.ini` into `scripts`.
3. Start the game. `scripts\NFSU2_Rumble.log` should say `hooked: 0x406460 matches speed2.exe v1.2 US`.

To uninstall, delete the two files (and the `.log`). To turn rumble off but keep the files, set `Enabled = 0`.

Building from source: open `src\NFSU2_Rumble.sln` (Visual Studio 2022 or later, v143 toolset, Win32) or run MSBuild with `-p:Configuration=Release -p:Platform=Win32`. The ASI lands in `build\Release\`. The build also runs the host-side tests.

The build also makes `build\Release\NFSU2_Rumble_Calibrate.exe`, a console tool for measuring a pad's motors. It isn't part of the mod and doesn't need the game or the ini. Run it with the pad in your hands (`NFSU2_Rumble_Calibrate.exe [pad]`, pad 0 - 3, default the first connected one). It plays the heavy motor, then the light motor, from 2 % to 40 % in 2 % steps, each for 1.5 s with a second of silence between, and prints each level as it plays. The lowest level you clearly feel spinning is that motor's floor. Weaker levels feel like a dull wobble or nothing, so the mod plays them as nothing. The motor floor constants in `src\inc\RumbleCore.h` come from this measurement. Ctrl+C stops it, and the motors are always switched off on exit.

## Settings

Everything is in the `[Rumble]` section of `NFSU2_Rumble.ini`, next to the ASI. Edit it, save it, then restart the game. A missing key, or a value that isn't a number, keeps the default. Strengths are clamped to 0.0 - 2.0 and the choices to their range, the same way MW does it.

| Key | Default | What it does |
|---|---|---|
| `Enabled` | 1 | 0 turns the mod off completely, and nothing is hooked. |
| `Intensity` | 1.0 | Overall strength of all rumble (0.0 - 2.0). |
| `LeftMotorScale` | 1.0 | Strength of the left, low-frequency (heavy) motor (0.0 - 2.0): the heavy pulses (hits, landings, hard bumps, the NOS kick, the strong and max gear knocks) and the steady roll on off-road and water. |
| `RightMotorScale` | 1.0 | Strength of the right, high-frequency (light) motor (0.0 - 2.0). |
| `SwapMotors` | 0 | 1 swaps the left and right motors. |
| `Impacts` | 1.0 | Wall, car and object hits, and scrapes along barriers (0.0 - 2.0). |
| `Surface` | 1.0 | Kerbs, bumps, landings, off-road, and the faint road baseline (0.0 - 2.0). |
| `Tyres` | 1.0 | Brake lockup, wheelspin and slides (0.0 - 2.0). |
| `Car` | 1.0 | NOS, gear shifts, the drag shift-timing cue and the engine (0.0 - 2.0). |
| `GearShift` | 2 | Gear change knock: 0 = off, 1 = low (a right-trigger tick only), 2 = medium (a light-motor and right-trigger tick), 3 = strong (adds the heavy motor), 4 = max (everything at full power). |
| `ImpulseTriggers` | 2 | Trigger rumble (Windows 10 or later): 0 = off, 1 = always, 2 = auto. |
| `TriggerIntensity` | 1.0 | Strength of the trigger rumble (0.0 - 2.0). |
| `TriggerPedalScaling` | 1 | 1 = trigger rumble grows with how far the pedal is pressed, 0 = full strength as soon as it is pressed. |
| `Telemetry` | 0 | 1 = logs every car snapshot and detected event to a CSV (see below). |
| `Pad` | 0 | The XInput pad that rumbles: 0 - 3, or -1 for the pad you used last. Not in MW. |

**The ini is the only switch.** The game's own pause-menu "Feedback" option belongs to the DirectInput wheel path and has no effect on this mod, on or off.

**Pad.** XtendedInput 2.7 reads pad 0, so the default fits a single pad. With `-1` the rumble follows whichever pad's input changed last, starting on the first connected pad.

**Trigger rumble.** LT plays brake lockup. RT plays wheelspin, slides, NOS, gear shifts and the shift-timing cue. Trigger rumble goes through Windows.Gaming.Input, which can't target one pad, so it plays on every connected gamepad. That's why auto mode (`2`) uses it only while exactly one real Xbox pad is connected and Steam's virtual pad isn't present. Otherwise it falls back to plain rumble on the motors. With `1` it is always on, on every connected Xbox pad.

## What you feel

- **Impacts:** hits on walls, cars and objects, scaled by how hard they were, and a scrape buzz along barriers. Impacts come from the game's collision events. If those can't be hooked, a sudden drop in speed is used instead.
- **Surface:** a quick run of knocks on kerbs and rumble strips, bumps and landings from the wheel loads (not working yet: the load offset reads 0, ticket 15), rougher textures on grass, dirt, gravel and cobbles, and a very faint road baseline while the car moves, never louder than any event. A stopped car with the engine running is only the faint engine shimmer.
- **Tyres:** lockup when braking too hard, wheelspin when launching too hard, and a slide that builds while drifting.
- **Car:** a short knock on each gear change, a kick when NOS engages plus a faint buzz while it burns, a faint engine shimmer on the light motor while the engine runs with a light buzz near the redline (not in drag races), and in drag races a short cue on a Perfect Shift or a Missed Shift, and on nothing else.

Hits briefly duck the textures so they read clearly. A texture that keeps running for several seconds slowly fades so it doesn't numb your hands, and comes back after a short quiet spell.

Rumble plays in races and free roam. During the pre-race countdown only the engine and the baseline play, and since the car stands still on the grid that is just the engine. It stops at once when you pause or the game loses focus (alt-tab). It is off in menus, the garage, the car preview, replays, the pre-race fly-by and intro, and whenever the game's AI drives your car. The motors also stop when the game closes, and a watchdog stops them if the game stops ticking.

## Logs

- `scripts\NFSU2_Rumble.log` is rewritten on each start. It records the settings the mod read, whether it hooked the game (and why not, if it didn't), the collision hook, and which path trigger rumble takes.
- `scripts\NFSU2_Rumble_telemetry_<date-time>.csv` is written only with `Telemetry = 1`, a new file each time the game starts. It gets one row per frame while driving: the game state, speed, velocity, gear, RPM, pedals, wheel loads, surfaces, NOS, per-wheel slip and skid, collision contacts, and the events the mod detected on that frame (impact, landing, bump, scrape, gear shift, NOS engage, shift cue), then the levels the pad was left at (heavy and light motor, left and right trigger, in percent) and whether they went through the trigger path or plain XInput. It is meant for tuning and grows quickly, so leave it off for normal play.

## Limitations

- **Windows 8 or later.** The ASI links `XINPUT1_4.dll`, which Windows 7 doesn't have, so it won't load there. Trigger rumble needs Windows 10 or later.
- **Not play-tested yet.** Every game address and offset (the car fields, surfaces, NOS, slip, collision data, the game-state flags) was found by static analysis of `speed2.exe` and checked by host-side tests. None of them has been confirmed in the game yet. Some strengths and thresholds, and the surface table that decides which ground counts as a kerb, will likely change after play-testing. Use `Telemetry = 1` to report what you see.
- **Player 1 only.** Split-screen player 2 gets no rumble.
- **Force-feedback wheels** are left alone: the mod always calls the game's own feedback code, so a real wheel keeps working as before. Coexistence with NFSU2 Wheel Fix (`ffb.asi`) is not tested.

## Left out

Every rumble category and effect from MW that has a counterpart in UG2 ships. These were left out:

- **Engine overheating in drag races** (GameCube "Engine Heat"). The engine temperature field hasn't been found on PC, so there is no reliable signal for it.
- **The GameCube "Shock Sway" body-roll pulse.** No PC equivalent was found. Small bumps play the MW bump knock instead.
- **Blown tyres, spike strips and blown engines** (MW). UG2 has no such events.
- **A dedicated drift texture.** The slide texture covers drifting, as in MW.

## Credits

- Every UG2 address, global and function name the mod uses comes from [troikoss/nfsu2-re](https://github.com/troikoss/nfsu2-re) (MIT), at commit `1087484`, mainly `OriginalSymbols.ld`. They are credited in the code comments and the research notes under `docs/research/`.
- The rumble core (mixer, envelopes, ducking, fatigue fade, gear-shift presets, trigger rumble with auto mode, XInput output) is copied from the MW rumble fork, [shaneomac1337/NFS-XtendedInput](https://github.com/shaneomac1337/NFS-XtendedInput) @ `b5aa64c` (MIT), itself a fork of [NFS-XtendedInput](https://github.com/xan1242/NFS-XtendedInput) by xan1242 and Berkay Yiğit.
- Bundled libraries: [injector](https://github.com/thelink2012/injector) (`src/inc/injector/LICENSE`), [mINI](https://github.com/metayeti/mINI) (`src/inc/mINI/LICENSE`), [doctest](https://github.com/doctest/doctest) (tests only).
- Built with AI assistance (Claude Code).

MIT License. Rumble: Copyright (c) 2026 Martin Penkava.
