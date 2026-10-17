# 14: Full ini and README

**What to build:** A player can install and tune the mod from the shipped ini and README alone, with the same keys and defaults as the MW mod.

**Blocked by:** 07, 08, 09, 10, 11, 12.

**Status:** resolved

- [x] The shipped ini has every `[Rumble]` key from MW plus the pad key, with the MW defaults and a comment on each
- [x] The game's Feedback option has no effect (ADR 0001), and the README says the ini is the only switch
- [x] A host test checks that the shipped defaults match the MW values
- [x] The README covers installing next to XtendedInput 2.7 and Widescreen Fix, every setting, the supported exe and the telemetry log, and credits troikoss/nfsu2-re (MIT) for the UG2 addresses
- [x] Effects left out for lack of a reliable signal are listed

## Comments

Implemented on `ticket/14-ini-readme`.

- **Keys.** `RumbleReadSettings` (`src/inc/RumbleConfig.h`) now also reads `Intensity`, `LeftMotorScale`, `RightMotorScale`, `SwapMotors`, `Impacts`, `Surface`, `Tyres`, `Car` and `GearShift`. They are read and clamped the same way as MW `InitConfig` @ b5aa64c: strengths to 0-2, `GearShift` to 0-4, non-zero = on. Before this ticket the core applied them but the ini never set them. The startup log line shows every key.
- **Shipped ini.** `data/NFSU2_Rumble.ini` has the 14 MW keys plus `Pad`, with the MW defaults from `data/Config-MW/NFS_XtendedInput.ini` and a comment line above each key. The comments go above the key, not after it, because inline comments would end up in mINI's values.
- **Tests** (`tests/RumbleConfigTests.cpp`): parsing and clamping for each new key. Two tests parse the real `data/NFSU2_Rumble.ini`, found through `__FILE__`. One checks that it has exactly the 15 keys. The other checks each value against the MW literal and the settings the mod reads from it. A third test checks the defaults used when there is no ini. 213 cases pass in Debug and Release.
- **Feedback option.** Confirmed statically: nothing in `src/` reads `0x83AA64`/`0x5EB420`. The tick detour runs at the entry of `0x406460`, before its Feedback branch (`pc-tick-hook.md` §2). The collision detour runs at the entry of `0x5a9620`, before that function's Feedback test (`collision-events.md`). Toggling the option in game is not checked, and whether the PC pause menu even shows it is still unknown.
- **Left out** (README "Left out"): GC Engine Heat (the drag engine-temperature field was not found on PC), GC Shock Sway (no PC signal; bumps use the MW knock), MW blown tyre, spike strip and engine blown (UG2 has no such events), and a dedicated drift texture (by spec). Every other MW category and effect ships.
- **README limitations:** the ASI links XINPUT1_4, so it needs Windows 8 or later, and trigger rumble needs Windows 10. Every address is static RE that is not yet play-tested. Split-screen P2 is not supported. FF wheels are untouched.

### Manual steps (in game)

1. Copy `build\Release\NFSU2_Rumble.asi` and `data\NFSU2_Rumble.ini` to `scripts\`. The log's first line should list every key with its default: `Enabled=1 Telemetry=0 Pad=0 Intensity=1.00 LeftMotorScale=1.00 RightMotorScale=1.00 SwapMotors=0 Impacts=1.00 Surface=1.00 Tyres=1.00 Car=1.00 GearShift=2 ImpulseTriggers=2 ...`.
2. Set `Intensity = 0`: no rumble at all, and no trigger rumble either if `TriggerIntensity` is also 0. Set `Intensity = 2`: hits are clearly stronger.
3. Set `Impacts = 0`: walls give nothing, but kerbs and shifts still rumble. Repeat with `Surface`, `Tyres` and `Car` set to 0.
4. Set `LeftMotorScale = 0`: only the light motor buzzes. Set `SwapMotors = 1`: the heavy feel moves to the other side.
5. Toggle the pause-menu Feedback option, if the menu shows it, both ways: the rumble doesn't change. Note whether the option is visible.
6. Check that the README's install steps work on a clean install.

- 2026-10-17 (implement-spec): Code complete and merged to `feature/ug2-rumble` (bba6cea). All acceptance criteria met.
