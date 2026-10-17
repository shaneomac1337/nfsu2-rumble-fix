# UG2 NOS-engaged signal

Date: 2026-10-17. Ticket: `.scratch/ug2-rumble/issues/09-nos.md`. Target: NFSU2 PC v1.2 US `speed2.exe` (SHA-256 in `docs/tooling.md`).

**Credit.** Function names and the nitrous field names come from [troikoss/nfsu2-re](https://github.com/troikoss/nfsu2-re/tree/1087484d3a96cfa9a2a9e3aeea614b878941e053) at `1087484` (MIT), mainly `src/Speed/Indep/Src/Physics/NitrousState.cpp` (`GetNitrousRemaining`, `GetNitrousElapsed`, `FinishNitrous`, `GetNitrousIndex`, `IsTickSet`). This note adds the static checks in Ghidra (a copy of `D:\GhidraProjects\NFSU2`, `/speed2.exe`), where the nitrous state sits in the car, who starts and ends a burn, and the burst-mode flag.

**Status.** **Unconfirmed (static).** Read off the code, not yet watched in a running game. The manual steps in the ticket's comments confirm it from the telemetry log.

## 1. The signal

The nitrous state is a block inside the car at **`car + 0x40`** (`car = *(void**)HumanSteering`, the same pointer the snapshot reader uses). Every caller passes `ECX = car + 0x40`: `0x5ECDF0` (`ADD ECX,0x40; JMP 0x59FA30`), `0x5ECDB0`, `0x5EB530`/`0x5EB560` (`LEA ECX,[car+0x40]`), the human update `0x420810` and the input handler `0x602BD0`.

| Field | Nitrous offset | Car offset | Meaning |
|---|---|---|---|
| Capacity | `+0x414` (int, ticks) | `car+0x454` | total charge; `GetNitrousElapsed` divides by it |
| Charge at start | `+0x418` (int) | `car+0x458` | copied from `+0x41C` on start when `nitrousResetMode` is set |
| Charge left | `+0x41C` (int, ticks) | `car+0x45C` | what is left; `FinishNitrous` banks the unused charge back here |
| **Start tick** | **`+0x420`** (int) | **`car+0x460`** | clock tick the current burn started. **0 or `0x7FFFFFFF` = not burning** (troikoss's `IsTickSet`) |

**NOS engaged ⇔ `car+0x460` is neither 0 nor `0x7FFFFFFF`.** `RumbleUG2NosEngaged` in `src/inc/RumbleGame.h`.

## 2. Evidence

- **`StartNitrous` `0x59FAF0`.** If `IsNitrousAvailable 0x59FAA0` (start tick unset and the remaining fraction above the lowest of `nitrousThresholds`), it stores the current clock (`realTimer8651AC` or `hudClock86518C`, picked by `0x5F00F0`) into `+0x420`. This is the only writer of a live value.
- **`FinishNitrous` `0x592500`.** If the start tick is set: banks the remaining charge into `+0x41C`, clears `+0x418` when `nitrousResetMode`, and writes **0** to `+0x420`.
- **`GetNitrousIndex` `0x59FA30`.** Returns 0 when the start tick is unset. While set it returns the stage (1-3) from the remaining fraction (`GetNitrousElapsed 0x5925B0`), and calls `FinishNitrous` when the fraction drops below the lowest threshold: running out ends the burn the next time anything asks for the stage. It has 21 callers (physics, HUD, audio, AI), so that is most likely within the frame.
- **The player's button, `0x602BD0`** (a `thiscall` input handler, `RET 0xC`, byte argument = pressed):
  - pressed: `0x5EB560` (available) → `StartNitrous`, and on success the game plays its own wheel FF effect `0x0F` at 1.0 through `0x56ED10`;
  - released: if `0x5EB530` (burning) and **`nitrousResetMode` (`*(int*)0x7FBEDC`, initialised to 1 in the image)**, `FinishNitrous`. So on PC v1.2 NOS is burst-based: letting go of the button ends the burn and keeps what is left.
- **Human update `0x420810`.** While the input's byte `+0x1FF` is set: if `GetNitrousIndex == 0` it calls a vtable slot `+0xA4` (likely the engage sound or effect), then `StartNitrous`. A held flag that only takes effect when the burn is not running.
- **AI `0x42ABD0`** finishes an AI car's burn on its own conditions. **Finish line `0x5EA530`** finishes the player's burn when it crosses the line.
- **Replay `0x5F8900`** rebuilds the nitrous state from the recorded frame (`FinishNitrous`, then `StartNitrous` when the frame's byte `+0x8C` is set). The rumble is off in replay anyway.
- **HUD `NitrousUpdate 0x4C7B20`** only reads `GetNitrousElapsed` for the gauge. It is not a source.

## 3. What the mod does with it

- Reader (`src/NFSU2_Rumble/CarReader.cpp`): `nosStart = *(int*)(car+0x460)`, `nosLeft = *(int*)(car+0x45C)`.
- Snapshot: `nosEngaged = RumbleUG2NosEngaged(car)`, which drives the core's NOS sustain texture.
- Detector (`RumbleDetectNos` in `src/inc/RumbleDetectors.h`): the rising edge of `nosEngaged` on a live Driving tick is `nosEngage`, which starts the core's kick. NOS already burning on the first tick after a reset (pause, focus loss, a skipped tick) is held, not engaged: sustain but no kick.
- Telemetry: columns `nosEngaged,nosStart,nosLeft` after `surfaceFlag1`.

## 4. Open (needs the game)

- That `car+0x460` really goes non-zero on the button press and back to 0 on release and on running out, in the same frame or the next.
- That `car+0x45C` falls burst by burst (a sanity check that the block is the nitrous one).
- Whether the clock in `+0x420` can ever be exactly 0 at the start of a race (it would read as not burning for that burn).
- Online: `0x5F00F0` picks the real-time clock there; untested.
