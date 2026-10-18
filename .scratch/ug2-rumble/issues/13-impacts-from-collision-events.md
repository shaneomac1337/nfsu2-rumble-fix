# 13: Impacts from collision events

**What to build:** If the game's contact events can be read, impacts tell scrapes, wall hits and car hits apart and scale with force, not just with the speed drop.

**Blocked by:** 06.

**Status:** ready-for-human

- [x] The arguments of the contact events and of the audio collision wrappers reversed: impulse or closing speed, the other object's type, and the start and end of contact
- [x] If usable: scrapes play a scrape texture, wall and car hits play impacts scaled by force, and the speed-drop rule stays as the fallback
- [x] Host tests cover each kind of impact and the fallback
- [ ] Verified in game on barrier scrapes, wall hits and car hits
- [ ] If not usable: a write-up says why, and the speed-drop rule stays (n/a: usable)

## Comments

- Verdict: **usable**, from static RE only. Full write-up: `docs/research/collision-events.md`.
  - `0x5a9430`/`0x5a9570` are `CollisionEvent::Construct`/`Destroy`: the start and end of a contact. Neither carries a force. The audio wrappers `0x483e20`/`0x483e40` take only the event.
  - The force arrives in `CollisionEvent::Accumulate(point*, impulse*, slideSpeed)` at `0x5a9620` (`__thiscall`, `RET 0xC`), called once per impulse by the resolver `0x5af0e0`. It still holds the GameCube's impact-rumble trigger: `|impulse| · min(1, 1.3/mass)`, ×10 against world objects, inputs 2 .. 11 (the PC type table at `0x7fb7d8` has the GC values).
  - The other body's `type11`: 0 car, 1 world object, 3 track polygon (walls, barriers, ground; the face normal tells a wall from the ground).
- Code:
  - `src/inc/RumbleCollisions.h` (pure): `RumbleContactReading`, `RumbleCollisionFrame`, `RumbleAddContact`, `RumbleClassifyContact`, `RumbleImpactInput`, and the hook's prologue check, log line, patch and trampoline.
  - `src/NFSU2_Rumble/CollisionHook.{h,cpp}`: the detour (same discipline as the tick hook: check 9 bytes, steal 6, log and fall back) and `RumbleReadContact`.
  - `RumbleDetectors.h`, section "Collisions (ticket 13)": `RumbleDetectCollisions` runs the ticket 06 speed-drop rule as its fallback and replaces its call line in `RumbleDetectEvents`.
  - `RumbleUG2Sample` and `RumbleDetectorInput` gained `collisions`. `dllmain.cpp` adds contacts on the game thread (no lock) and hands them to the next sampled tick. The telemetry CSV has `contacts,hitInput,hitKind,slide` right after the event columns (before ticket 10's tyre columns).
- Rules: a wall, car or object hit with input ≥ 2 is an impact, 0.25 at input 2 rising linearly to 1.0 at 11, with a 0.15 s minimum gap. `scrapeSpeed` is the fastest slide against a wall, car or object. Ground contacts are neither (the landing detector owns them). The speed-drop rule decides only when no contact came within 0.1 s of the tick. Contacts older than 0.25 s are dropped.
- The hook is installed only when the tick hook is. When its check fails the log says `collision events: not hooked, ...; impacts use the speed-drop rule`.
- Tests: `tests/RumbleCollisionTests.cpp` (accumulation, every hit kind, scrape, fallback, stale contacts, gap, states, hook bytes, telemetry) plus one path test in `RumblePlayerTests.cpp`. 164 cases pass in Debug and Release after merging the feature branch (tickets 08, 09, 10). The Release detour was checked in the disassembly: ECX kept, the three arguments re-pushed in order, `ret 0Ch`.
- Unconfirmed: the impulse units (the 2 .. 11 range assumes the GC scale), that barriers are type 3 and not type 1, the slide-speed range, that pushing against a wall stays under input 2, and split screen.

### Manual steps (in game, XtendedInput 2.7 + Widescreen Fix, Xbox pad on slot 0)

1. Copy `build\Release\NFSU2_Rumble.asi` and `data\NFSU2_Rumble.ini` to `scripts\`, set `Telemetry = 1` and start the game. `NFSU2_Rumble.log` should show `hooked: ...` for the tick and then `hooked collision events: 0x5a9620 matches speed2.exe v1.2 US`. If it says `not hooked`, note the bytes. Impacts then still work through the speed-drop rule.
2. Start a quick race and touch anything. The log gets one line `collision events: first contact on the player's car, <kind>, mass <m>`. Note the mass (about 1.2–1.8 expected).
3. Scrape along a barrier at 20–30 m/s. The pad gives a continuous scrape buzz, not a crash, and it stops soon after you leave the barrier. In the CSV, `hitKind` is `wall`, `slide` is roughly 5–25 and `impact` stays 0.
4. Hit a wall head-on at about 10 m/s, then at about 30 m/s. Both give an impact and the second is clearly stronger. Note `hitInput` for both (it should fall roughly within 2–11, saturating on the hard hit).
5. Tap an AI car, then T-bone one. Both rumble with `hitKind` = `car`, and the T-bone is much stronger. Push an AI car slowly for a few seconds: there should be no repeated hits (`hitInput` < 2 while pushing).
6. Knock over a sign, cone or bin, if the track has one. Note `hitKind` (`object` expected) and `hitInput`.
7. Land a jump hard. `hitKind` may read `ground`, but the collision path makes no impact (any rumble comes from the landing detector).
8. Pause straight after a hit and resume: no stray hit on resume. In instant replay: no rumble.
9. If `hitInput` is off scale (always tiny or always huge), report the values: the constants `RUMBLE_COLLISION_MIN_INPUT`/`_FULL_INPUT` need recalibrating. If barriers read `object`, report that too.
10. Tick the in-game box when 3–8 hold.

- 2026-10-17 (implement-spec): Code-side work merged to `feature/ug2-rumble` (bba6cea), including the code-review fixes. The unchecked boxes above need a human: in-game play-testing or live observation (see the manual steps in earlier comments). Set to resolved once they pass.
