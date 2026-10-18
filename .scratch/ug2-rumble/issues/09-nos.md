# 09: NOS

**What to build:** Engaging nitrous gives a short kick, then a faint sustain while it burns.

**Blocked by:** 06.

**Status:** ready-for-human

- [ ] The NOS-engaged signal found, confirmed with telemetry and written up. Leads: the nitrous stage computed from the remaining fraction, the HUD nitrous update, and the drivetrain's nitrous elapsed/remaining
- [x] NOS state added to the car snapshot and the telemetry log
- [x] A rising edge plays the engage kick; a faint sustain plays while NOS is active and stops when it ends or runs out
- [x] Host tests cover the rising edge, the sustain, and no kick while the state is just held
- [ ] Verified in game on short bursts and full-length NOS

## Comments

**Implemented on `ticket/09-nos` (static RE only; nothing checked in game).**

- Signal: the nitrous block at `car+0x40`. Its start tick `car+0x460` (nitrous `+0x420`) is set by `StartNitrous 0x59FAF0` and cleared by `FinishNitrous 0x592500`. NOS engaged = neither 0 nor `0x7FFFFFFF`. Burst mode (`nitrousResetMode 0x7FBEDC = 1`): releasing the button ends the burn. Write-up: `docs/research/nos.md` (unconfirmed, static). The first box stays open until the telemetry below confirms it.
- Code: `RumbleUG2Car::nosStart/nosLeft` and `RumbleUG2NosEngaged` (`RumbleGame.h`), the reader (`CarReader.cpp`), `RumbleDetectNos` (`RumbleDetectors.h`), telemetry columns `nosEngaged,nosStart,nosLeft` after `surfaceFlag1`. The kick and sustain are the MW core's existing NOS effect (heavy 1.0 → 0.5 over 0.5 s, light 30 %; sustain heavy 15 %, light 30 %). The deviations from the GC are recorded in `gc-rumble.md` §8.1.
- Tests: `tests/RumbleNosTests.cpp`, plus two snapshot tests and a telemetry test in `tests/RumbleGameTests.cpp`.

**Manual steps (in game, XtendedInput 2.7 + Widescreen Fix, `Telemetry = 1`):**

1. Quick race in a car with NOS. Before the start, check the log: `nosEngaged` 0, `nosStart` 0 (or 2147483647), `nosLeft` a positive number.
2. Countdown: hold the NOS button. Expect no kick. If `nosEngaged` goes to 1 here, note it.
3. After the start, tap NOS for about 0.3 s. Expect one line with `nosEngage` 1 on the press, `nosEngaged` 1 for the burst, a short kick on the pad and then a faint buzz, both stopping on release. `nosLeft` should drop after the burst.
4. Hold NOS until the gauge is empty. Expect one kick, a faint sustain for the whole burn, and silence on the tick `nosEngaged` goes back to 0. Note how many ticks after the gauge empties that happens.
5. Several short bursts in a row: one kick each, never one while held.
6. Pause (Esc) mid-burn and resume while still holding: no second kick, and the sustain carries on (or ends, if the game ends the burn on pause: note which).
7. Alt-tab mid-burn and back: same as 6.
8. Free roam: one burst, same as 3.
9. Replay of a race with NOS: no rumble.
10. If 3-5 match, tick the first and last boxes. Otherwise record the `nosStart` values seen and reopen the RE.

- 2026-10-17 (implement-spec): Code-side work merged to `feature/ug2-rumble` (bba6cea), including the code-review fixes. The unchecked boxes above need a human: in-game play-testing or live observation (see the manual steps in earlier comments). Set to resolved once they pass.
