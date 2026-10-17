# Collision events on PC (ticket 13)

Static RE only: Ghidra project copy of `D:\GhidraProjects\NFSU2` (`/speed2.exe`, v1.2 US, SHA `f9dd86c0…68a7`), names and layouts from troikoss/nfsu2-re @ 1087484 (MIT): `src/Speed/Indep/Src/Physics/Collision/Collision.h`, `CollisionBody.cpp`, `CollisionResponse.cpp`. Nothing here has been seen live yet.

## Verdict

**Usable.** The PC build still has the GameCube's impact trigger, intact, inside `CollisionEvent::Accumulate` (`0x5a9620`), the PC counterpart of GC `Collision::AddImpulse`. It is called once per impulse the contact resolver applies and gets the impulse vector and the sliding speed directly. The mod hooks it and reads the other body's type, so it can tell walls, cars and world objects apart and scale hits by force. The speed-drop rule stays as the fallback (hook not installed, or no contact near the tick).

## The objects

| Object | Where | Fields used |
|---|---|---|
| `CollisionBodyWitness` (body pair) | pool `0x86b0bc` | `+0x238` bodyA, `+0x23C` bodyB, `+0x244` event |
| `CollisionEvent` (one contact, start to end) | pool `0x86b240` | `+0x08` start clock, `+0x0C` last-update clock, `+0x20` first point, `+0x30` last point, `+0x40` last slide speed, `+0x50` impulse sum, `+0x60` sum of \|impulse\|, `+0x64` witness |
| `CollisionBody` | | `+0x11` type: **0** `CarCollisionBody` (car at `+0x130`), **1** world object (`DynamicCollisionBody`, not a car), **3** `TrackPolygonCollisionBody` (walls, barriers, ground; face at `+0x60`, normal z at face `+0x78`). 2 is checked once in the code, meaning unknown |
| `MoverModeOwner` (the car) | | `+0x20` → `CarPhysicsRecord`, `+0x110` mass (`body110.mass0`) |

`CarCollisionBody::car130` is the same `MoverModeOwner*` the tick gets (`*(void**)HumanSteering`). The mod picks the player's contacts by comparing it with the car the tick sampled last.

## Contact start and end: `0x5a9430` / `0x5a9570`

- `0x5a9430 CollisionEvent::Construct(witness, point)`, `__thiscall`. `0x5a9b10 CollisionBodyWitness::CreateEvent` calls it, and that is called from `0x5ae220` and from the resolver `0x5af0e0` the first time a pair gets an impulse. It links the event into the list at `collisionEventOwner890080 + 8`, stores the point, calls the audio wrapper `0x483e20(event)` (only when a point is given) and both bodies' `AddEvent` (vtable `+0x80`). For car vs car with `context14->value4` 1 and 4 (inferred: player and cop) it posts game message `0x20004` (`0x5e0360`). Then it bumps `wallContacts120` on the non-polygon body when the other is a near-vertical polygon (`0x5a0160 IsWallContact`, |normal z| < 0.1), or `carContacts124` on both cars.
- `0x5a9570 CollisionEvent::Destroy()`, `__fastcall`. Called from `0x5ae470 ReleaseEvent` (from `0x5b2270`/`0x5b22b0`) and `0x5fa6f0`. It unlinks the event, calls `0x483e40(event)` and undoes the counters. An event stays alive 0.3 s after its last update (`0x592bd0`).
- **Neither carries a force.** They are bookkeeping for the start and end of a contact, so they are not the hook point.

## The audio wrappers: `0x483e20` / `0x483e40`

`0x483e20(event)` forwards to the collision sound set `0x481cd0` only while `audioEnabled7FAAA8` is set and `audio82B884+0x13` is clear. That set keeps up to 10 sound objects per event, picking the class from `0x459680` (2 if `0x592d50`, 1 if `0x592c90` finds both values, else 0). The sound objects read the event's fields later. They take no impulse argument: the only argument is the event itself. So they add nothing beyond what `Accumulate` already sees.

## The force: `0x5a9620 CollisionEvent::Accumulate(point*, impulse*, slideSpeed)`

`__thiscall`, `RET 0xC`. Its only caller is `0x5af77a` in the resolver `0x5af0e0 CollisionContact::ApplyImpulse`, which passes the point, the impulse applied to the event's first body (`-total`), and `slideSpeed` = |tangential relative velocity| at the contact (the friction input, 0 below `collisionFrictionMinimumSpeed`). It is called once per resolved impulse, which can be several per frame.

What it does:
1. Sums the impulse into `+0x50` and |impulse| into `+0x60`, stamps `+0x0C` with the clock, and stores the point and `slideSpeed`.
2. Sparks and debris (`0x59fb70`, `0x5dc4c0`). Type 6 is sliding sparks, when `slideSpeed` is above a per-material threshold (table `0x800f70`, stride `0x98`). Type 5 is hit debris, when |impulse| is above `0x800f64`. Then camera shake and sounds (`0x4814e0`, `0x4792d0`).
3. **The GameCube impact rumble, still there.** For each body that is a car (`type11 == 0`) with a player (`car+0x18`), it takes `input = |impulse| · min(1, 1.3 / mass)` (`0x7a1830` = 1.3), ×10 (`0x7a1834`) when the other body's type is 1. When `gameFlow8900D8` is not 5 and the player's Feedback option (`0x5EB420`) is on, it calls `0x5727b0(0, player+8, input)`, the PC copy of `TriggerPortRumble`. The rumble type table at `0x7fb7d8` (stride 0x10) gives type 0 (Impact) priority 8 and the range `0x79dcb4` = inputs **2 .. 11 → scale 0.3 .. 2.0**, exactly the GC values. `0x5726d0`/`0x572390` are the PC copies of PortRumble and the 3-slot Rumbler. Nothing on PC drives a pad from them.

Prologue `55 8B EC 83 E4 F0 83 EC 34 53 56 8B F1`, the same shape as the tick's. Stealing 6 bytes (push ebp / mov ebp,esp / and esp,-16) is safe: nothing references `0x5a9621..0x5a962F` and no pointer to `0x5a9620` sits in the image. It addresses its arguments through ebp and returns through `mov esp,ebp / pop ebp / ret 0xC`.

## What the mod does with it

- Hook `0x5a9620` with the same prologue check, log line and fallback as the tick hook (`RumbleCollisions.h`, `CollisionHook.cpp`). It is installed only when the tick hook is. The handler runs before the original, inside `__try`.
- For a contact on the player's car, it classifies the other body: car, world object, wall (track polygon with |normal z| ≤ 0.7, which includes slopes and kerb sides), or ground (|normal z| > 0.7). It keeps per tick the strongest impact input (the game's own formula), what that contact was against, and the fastest slide against a wall, a car or an object.
- **Impact:** a wall, car or object hit with input ≥ 2, linear from 0.25 at input 2 to 1.0 at 11 (the GC range), with the same 0.15 s minimum gap as ticket 06.
- **Scrape:** `scrapeSpeed` = that slide speed, so the core's scrape texture plays while sliding along a barrier or a car.
- **Fallback:** the speed-drop rule decides the impact only when no contact came within 0.1 s of the tick. Contacts older than the 0.25 s tick gap (kept over a pause) are ignored.
- Telemetry gains `contacts,hitInput,hitKind,slide` right after the event columns, which is what the calibration needs.

Deviations from the game's own trigger:
- **The Feedback option doesn't gate it.** ADR 0001 makes the ini the only switch, so the hook doesn't hang off `0x5727b0`, which only runs when that option is on.
- **Ground contacts aren't impacts.** The chassis hitting the road is a landing, which the landing detector owns.
- **A 0.15 s minimum gap.** The GC has no gap: its 3 slots keep the strongest.

## Unconfirmed (needs the game)

- The impulse units. The 2 .. 11 range assumes the mass is in tonnes (the 1.3 cut-off suggests it) and that the impulse is in the same units the GC used. Check `hitInput` in the telemetry on a light tap, a hard wall hit and a T-bone.
- That type 1 really is cones, signs and bins, and that barriers are type 3 polygons and not type 1.
- That `slideSpeed` along a barrier is in a useful range for the core's scrape (1 .. 21 m/s).
- That sustained pushing against a wall or a car stays below input 2, so it doesn't re-fire impacts every 0.15 s.
- Split screen: two human cars share one `RumblePlayer`, and the contact filter follows the car the tick sampled last.

## Open lead

The PC carries the whole GC rumble engine: `TriggerPortRumble 0x5727b0`, the type table `0x7fb7d8`, and the other trigger sites `0x5f6350` and `0x602bd0`. A hook on `0x5727b0` could give every GC effect with the game's own inputs. It is gated by the Feedback option at least at the impact site, so it needs a look before anyone relies on it.
