# NFSU2 Rumble

Controller rumble for Need for Speed: Underground 2 on PC, played on XInput pads next to XtendedInput.

## Signals

**Car snapshot**:
What the mod reads from the player's car in one tick: speed, gear, RPM, throttle, wheel load, surfaces and the like.
_Avoid_: telemetry sample, vehicle state, feedback event

**Detected event**:
Something the mod infers from a change between car snapshots, such as an impact, a bump, a gear shift or NOS engaging.
_Avoid_: feedback event, game event

## Rumble

**Rumble effect**:
A named vibration the mod plays on the controller in response to car snapshots and detected events (Impact, Kerb, Lockup, ...).
_Avoid_: vibration, haptic, effect (alone)

**Rumble category**:
A user-facing group of rumble effects that share one strength setting: Impacts, Surface, Tyres, Car.
_Avoid_: channel, group

**Pulse**:
A one-shot rumble effect that plays a fixed envelope over time and then ends.
_Avoid_: burst, shot

**Texture**:
A continuous rumble effect whose strength follows a live value (speed, slip, RPM) for as long as it lasts.
_Avoid_: loop, constant effect

**Baseline** (retired 2026-10-18):
The faint light-motor road texture on smooth road that the user found too strong and asked to remove; smooth road and kerbs now play no road texture, and the **Tyre feel** in a corner is the only steady feel there.
_Avoid_: using it for anything current

**Motor floor**:
The lowest level a motor is ever driven at; anything weaker plays as nothing, so a motor is either off or clearly felt.
_Avoid_: deadzone, minimum level

**Kerb**:
The raised or striped strip at a road or track edge; covers rumble strips too.
_Avoid_: curb, rumble strip

**Shift-timing cue**:
A short pulse on a Perfect or Missed shift in drag races, and on nothing else.
_Avoid_: shift rumble, perfect-shift effect

**Redline hint**:
A light buzz near the top of the rev range that says "shift now", outside drag races and in a moving car; below it the engine plays nothing while driving.
_Avoid_: engine rumble, rev limiter buzz

**Tyre feel**:
The light-motor texture of the tyres working in a corner: it follows how much of the car's weight has moved across to one side, so a straight plays nothing, a gentle bend a faint shimmer and a hard corner more, never on the heavy motor. Each surface has its own grain (plain road, wet road, concrete, metal, kerbs, off-road, cobbles, water), so a change of tarmac is felt in the next corner.
_Avoid_: grip rumble, cornering force

**Engine shimmer** (retired 2026-10-18):
The faint light-motor texture that played whenever the engine ran in a moving car, swelling when the gas was pressed. The user found any steady feel on a straight too strong and asked for feedback from the tyres instead; use **Tyre feel**.
_Avoid_: using it for anything current

**Ducking**:
Temporarily lowering textures while an impact pulse plays so the impact reads clearly.
_Avoid_: sidechain, masking

**Fatigue fade**:
The slow lowering of a texture that has been running for several seconds, so long stretches don't numb the hands.
_Avoid_: decay, habituation

**Trigger rumble**:
Rumble played by the motors inside the LT/RT triggers of Xbox One and Series controllers.
_Avoid_: impulse triggers (only as the setting name), haptic triggers

**Auto trigger mode**:
Trigger rumble that switches itself on only when exactly one real Xbox controller is connected, and otherwise falls back to plain rumble.
_Avoid_: smart mode
