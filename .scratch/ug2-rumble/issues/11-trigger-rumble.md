# 11: Trigger rumble

**What to build:** On Xbox One and Series pads, LT rumbles with braking slip and RT with throttle slip and gear shifts. Auto mode keeps it off whenever it could reach the wrong device.

**Blocked by:** 08, 10.

**Status:** ready-for-human

- [x] Trigger rumble plays through Windows.Gaming.Input, loaded at runtime
- [x] `ImpulseTriggers` values: 0 = off, 1 = always, 2 = auto (the default). Auto turns on only with exactly one non-Steam Xbox controller and otherwise falls back to plain rumble
- [x] `TriggerIntensity` and `TriggerPedalScaling` behave as in MW
- [x] The triggers stop in every stop case from ticket 06
- [x] Host tests cover the auto-mode decision and pedal scaling
- [ ] Verified in game on a Series pad, and with a second pad connected to check the fallback

## Comments

### Implementation (branch `ticket/11-triggers`)

- The core already had the trigger mixing, the Windows.Gaming.Input backend and the auto rule (ticket 05, copied from
  MW @ b5aa64c). This ticket reads the keys and wires it into the ASI.
- `RumbleConfig.h`: `ImpulseTriggers` (clamped to 0-2), `TriggerIntensity` (clamped to 0-2), `TriggerPedalScaling`
  (non-zero = on), the same as MW `InitConfig`. A missing or non-numeric value keeps the default. `data/NFSU2_Rumble.ini`
  has the three keys.
- `dllmain.cpp`: `LoggedBackend` wraps `RumbleWinBackend` and writes one log line each time the trigger path's answer
  changes: WGI unavailable, the gamepad count, Steam's virtual pad, and whether that means WGI or plain XInput. The
  config line now shows the three keys. `combase.dll` is loaded at runtime: the ASI imports XINPUT1_4, KERNEL32,
  USER32 and ole32 only.
- Stop cases: pause, menus, replay, the countdown, focus loss (on a tick and from the watchdog), ticks stopping, a car
  read fault, `Stop` and stop-all all zero the triggers (host tests in `tests/RumbleTriggerTests.cpp`). On DLL detach
  the triggers are not zeroed: no WinRT calls under the loader lock. MW does the same, since the gamepads stop with
  the process.
- One known difference from MW (noted in `RumbleCore.h`): triggers are mixed on every tick, not only while on WGI. Their
  fatigue fade keeps running on XInput too. You only feel this when auto mode switches over in the middle of a texture.

### Manual steps (Series pad, XtendedInput 2.7 + Widescreen Fix)

1. Defaults (`ImpulseTriggers = 2`), one Xbox Series pad connected, Steam closed. The log should show
   `ImpulseTriggers=2 ...` and then `trigger rumble: 1 gamepad(s), motors and triggers through Windows.Gaming.Input`.
2. Drive and brake hard at speed until the wheels lock: LT pulses about 12 times a second. RT stays quiet.
3. Launch with full throttle and spin the rear wheels: RT buzzes. A half-pressed throttle buzzes less (pedal scaling).
4. Shift up and down (manual gearbox): each shift knocks RT. With `GearShift = 0` it doesn't.
5. Pause while LT is rumbling, then alt-tab while LT is rumbling. Both triggers stop at once each time.
6. Wait for the countdown before a race: no trigger rumble. In a replay: none.
7. Connect a second pad while driving. Within about a second the log shows `2 gamepad(s), plain XInput rumble`, the
   triggers stop, and the motors on pad 0 carry on. Unplug it again: the triggers come back.
8. Start Steam with Steam Input on for the game: the log names Steam's virtual pad and rumble stays on plain XInput.
9. `ImpulseTriggers = 1` with two pads: both pads get motors and triggers. `ImpulseTriggers = 0`: no trigger rumble,
   no `trigger rumble:` line in the log.
10. `TriggerIntensity = 0.5` halves the trigger strength and `0` silences the triggers. The motors don't change.
    `TriggerPedalScaling = 0`: lockup on LT is full strength at a light brake press too.
11. Quit the game while LT is rumbling: the trigger stops when the process exits.
12. Tick the last box.

- 2026-10-17 (implement-spec): Code-side work merged to `feature/ug2-rumble` (bba6cea), including the code-review fixes. The unchecked boxes above need a human: in-game play-testing or live observation (see the manual steps in earlier comments). Set to resolved once they pass.
