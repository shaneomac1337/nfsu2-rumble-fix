# 03: ASI skeleton that hooks safely

**What to build:** An `NFSU2_Rumble.asi` that the player drops into `scripts` next to XtendedInput 2.7 and Widescreen Fix. It hooks the tick only when the game code is exactly what it expects, always lets the original run, and never breaks the game.

**Blocked by:** 01.

**Status:** ready-for-agent

- [ ] The solution and project build a Win32 `.asi` with the v143 toolset and SDK 10.0, using the same injector and ini libraries as the MW fork
- [ ] On load the ASI reads `[Rumble] Enabled` and `Telemetry`; with `Enabled = 0` it installs nothing
- [ ] Before patching it checks the expected prologue bytes at `0x406460`. On a match it installs the detour, which always calls the original
- [ ] On a mismatch (wrong exe, already hooked) it installs nothing and writes one log line saying why. No message box
- [ ] Verified in game: it loads with XtendedInput 2.7 and Widescreen Fix, the log says hooked, and driving, menus and steering are unchanged
- [ ] The mismatch path verified (for example with a patched copy of the exe): the mod disables itself and logs why
