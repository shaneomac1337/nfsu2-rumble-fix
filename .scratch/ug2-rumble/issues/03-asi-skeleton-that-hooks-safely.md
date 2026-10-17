# 03: ASI skeleton that hooks safely

**What to build:** An `NFSU2_Rumble.asi` that the player drops into `scripts` next to XtendedInput 2.7 and Widescreen Fix. It hooks the tick only when the game code is exactly what it expects, always lets the original run, and never breaks the game.

**Blocked by:** 01.

**Status:** ready-for-human

- [x] The solution and project build a Win32 `.asi` with the v143 toolset and SDK 10.0, using the same injector and ini libraries as the MW fork
- [x] On load the ASI reads `[Rumble] Enabled` and `Telemetry`; with `Enabled = 0` it installs nothing
- [x] Before patching it checks the expected prologue bytes at `0x406460`. On a match it installs the detour, which always calls the original
- [x] On a mismatch (wrong exe, already hooked) it installs nothing and writes one log line saying why. No message box
- [ ] Verified in game: it loads with XtendedInput 2.7 and Widescreen Fix, the log says hooked, and driving, menus and steering are unchanged
- [ ] The mismatch path verified (for example with a patched copy of the exe): the mod disables itself and logs why

## Comments

- **Built (ticket 03 agent).** `src/NFSU2_Rumble/NFSU2_Rumble.vcxproj` (in `src/NFSU2_Rumble.sln`): Win32 DLL, `.asi`, v143, SDK 10.0, C++14, static CRT, links `xinput.lib`. Output `build\<Config>\NFSU2_Rumble.asi`. The injector and mINI 0.9.14 headers are vendored as plain files with their licenses in `src/inc/injector` and `src/inc/mINI`, copied from the MW fork (shaneomac1337/NFS-XtendedInput @ b5aa64c `src/inc`; mINI's own tests left out).
  - Pure, host-tested: `src/inc/RumbleHook.h` (prologue check, the log line, patch and trampoline bytes) and `src/inc/RumbleConfig.h` (ini -> `RumbleSettings`, file paths). Tests in `tests/RumbleHookTests.cpp` and `tests/RumbleConfigTests.cpp`; 52 cases pass in Debug and Release.
  - Game-touching: `src/NFSU2_Rumble/TickHook.cpp` (reads 9 bytes at `0x406460` under `VirtualQuery` + SEH, builds an executable trampoline `55 8B EC 83 E4 F0` + `jmp 0x406466`, writes `E9 rel32 90` at `0x406460`) and `src/NFSU2_Rumble/dllmain.cpp` (ini, log, install, stop-all on detach).
  - The ini is `NFSU2_Rumble.ini` next to the ASI (sample in `data/`). Missing file, section or key, or a non-number, keeps the default (Enabled 1, Telemetry 0). Telemetry is read and logged; the logger itself is ticket 04.
  - The log is `<asi name>.log` next to the ASI, rewritten on each start. It has one line about the outcome, then `first tick: device N` once the detour runs. No message box on any path.
- **Checked on the host without the game.** A scratch 32-bit exe mapped a stand-in function with the stock prologue at `0x406460`, loaded the Release and the Debug ASI, and called it as `__thiscall` with `(0.5f, 7)`.
  - The original ran with the same `this` and arguments, its `and esp,-16` realignment held, the stack balanced, and the log said `hooked` and `first tick: device 7`.
  - With byte 9 changed to `28`, the log said `unknown code ... (found 55 8B EC 83 E4 F0 83 EC 28 ...)` and the function ran unpatched.
  - With a second copy of the ASI loaded, that copy logged `already patched by another mod (found E9 ...)`.
  - Loaded into a process with nothing at `0x406460`, it logged `not readable` and did not crash. With `Enabled = 0` it logged `nothing installed`.
- **Manual steps for the two open boxes (human, needs the game).** Game: PC v1.2 US `SPEED2.EXE` (SHA-256 in `docs/tooling.md`) with XtendedInput 2.7 and Widescreen Fix installed (their ASI loader and `scripts` folder).
  1. Build Release, or take `build\Release\NFSU2_Rumble.asi`. Copy it and `data\NFSU2_Rumble.ini` into the game's `scripts` folder.
  2. Start the game. Open `scripts\NFSU2_Rumble.log`. Expect `NFSU2_Rumble: Enabled=1 Telemetry=0, hooked: 0x406460 matches speed2.exe v1.2 US`.
  3. Start a quick race and drive. Expect a second line `first tick: device 0` (or the device slot in use) once the race starts. Check that steering (pad and keyboard), the throttle, the brake and gear changes, the pause menu, the front-end menus and Widescreen Fix's aspect all behave exactly as without the ASI. Drive into a wall once: nothing should change, because this build plays no rumble yet.
  4. Quit to desktop. The game should close normally.
  5. Set `Enabled = 0` in the ini and start the game. Expect `..., nothing installed` and no `first tick` line. Set it back to 1.
  6. Tick box 1 (in game) if steps 2-5 hold.
  7. **Unknown-code path.** Copy `SPEED2.EXE` to `SPEED2_TEST.EXE` in the same folder; don't touch the original. In a hex editor, change file offset `0x6468` in the copy from `24` to `28` (the `sub esp,0x24` of `0x406460` becomes `sub esp,0x28`, which the game tolerates). Start `SPEED2_TEST.EXE`. Expect `not hooked: unknown code at 0x406460, not speed2.exe v1.2 US? (found 55 8B EC 83 E4 F0 83 EC 28, expected 55 8B EC 83 E4 F0 83 EC 24)`, no `first tick` line after a race, and no message box. The game should play normally. Delete the copy afterwards.
  8. **Already-hooked path.** Copy `scripts\NFSU2_Rumble.asi` to `scripts\NFSU2_Rumble_B.asi` and start the stock exe. `NFSU2_Rumble.log` should say `hooked` and `NFSU2_Rumble_B.log` should say `not hooked: 0x406460 is already patched by another mod (found E9 ...)`. If the loader loads them the other way round, the two logs swap. Delete the copy and its log afterwards.
  9. Tick box 2 if steps 7 and 8 hold.
- **Left open.** The detour samples nothing yet. The car snapshot read (with the type-2 double-call dedupe) is ticket 04's `OnTick` in `dllmain.cpp`. The `first tick` line proves the detour runs, not how often it runs. The call-rate checks from ticket 01 still need a live session.

- 2026-10-17 (implement-spec): Code-side work merged to `feature/ug2-rumble` (bba6cea), including the code-review fixes. The unchecked boxes above need a human: in-game play-testing or live observation (see the manual steps in earlier comments). Set to resolved once they pass.
