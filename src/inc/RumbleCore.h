/*
// clang-format off
//
//    MIT License
//    Rumble: Copyright (c) 2026 Martin Penkava
//
// clang-format on
*/

// Game-agnostic rumble core.
//
// Upstream: shaneomac1337/NFS-XtendedInput @ b5aa64ca241c43ad2fbab316896f2ccf43efea96, src/NFS_XtendedInput_Rumble.h
// (master, "Fork README banner and copyright lines"). Copied, not shared; merge back later.
//
// What changed against the fork:
// - The effect logic is lifted out of the MW IFeedback class. RumbleEffects takes a neutral car snapshot, the detected
//   events of the tick, the time and the settings, and returns motor and trigger levels.
// - The [Rumble] globals became RumbleSettings, passed in on every call.
// - XInput and Windows.Gaming.Input sit behind RumbleBackend, so the core (and its test exe) needs neither. The real
//   backend is RumbleWin.h, included only by the ASI.
// - Dropped as MW only: the IFeedback vtable, COLLISION_INFO and the collision formulas, the code patches, the vehicle
//   and Attrib surface access, the blown tyre wave, engine blown, and the telemetry columns.
// - Events start their effects before the tick's sample, so a hit plays its first envelope point on the tick it is
//   detected (MW started collisions between ticks and advanced them by one dt first).
// - Trigger levels are mixed on every tick, not only while the output is on Windows.Gaming.Input; the output drops them
//   on XInput.

#pragma once

#include <math.h>
#include <stdlib.h>

enum RumbleCategory {
  kRumbleImpacts,  // hits, scrapes
  kRumbleSurface,  // kerbs, bumps, landings, road texture
  kRumbleTyres,    // lockup, wheelspin, slides
  kRumbleCar,      // NOS, shifts, engine
  kRumbleCategoryCount,
};

// gear shift feel presets ([Rumble] GearShift)
enum RumbleShiftPreset {
  kShiftOff,
  kShiftLow,
  kShiftMedium,
  kShiftStrong,
  kShiftMax,  // everything at full power
  kShiftPresetCount,
};

// [Rumble] ImpulseTriggers. Only Windows.Gaming.Input reaches the trigger motors, and it can't target one pad.
enum RumbleTriggerMode {
  kTriggersOff,
  kTriggersOn,    // always, to every WGI gamepad
  kTriggersAuto,  // only while exactly one real Xbox pad (not Steam's virtual one) is connected
  kTriggerModeCount,
};

// the [Rumble] ini section; the defaults are the MW fork's shipped values
struct RumbleSettings {
  bool  enabled                        = true;  // the only switch (ADR 0001)
  float intensity                      = 1.0f;
  float leftMotorScale                 = 1.0f;  // low frequency (heavy) motor
  float rightMotorScale                = 1.0f;  // high frequency (light) motor
  bool  swapMotors                     = false;
  float category[kRumbleCategoryCount] = {1.0f, 1.0f, 1.0f, 1.0f};
  int   gearShift                      = kShiftMedium;  // RumbleShiftPreset
  int   impulseTriggers                = kTriggersAuto;  // RumbleTriggerMode
  float triggerIntensity               = 1.0f;
  bool  triggerPedalScaling            = true;  // trigger effects grow with how far the pedal is pressed
  bool  telemetry                      = false;
};

// --- inputs ---

const int RUMBLE_MAX_WHEELS = 4;

// what the game is doing; everything but driving and the countdown is silent. Zero is the silent menus state.
enum RumbleGameState {
  kRumbleMenus,      // FE, garage, car preview
  kRumblePaused,     // also focus lost
  kRumbleReplay,
  kRumbleIntro,      // pre-race fly-by and intro, before the countdown: silent, as on the GC
  kRumbleAutopilot,  // the AI drives the player's car (driver type 2, after the finish line?): silent
  kRumbleCountdown,  // pre-race countdown: the engine and the road roll only
  kRumbleDriving,    // races and free roam
};

// the player drives: every effect and every detected event
inline bool RumbleIsLive(RumbleGameState state) { return state == kRumbleDriving; }
// anything plays at all: driving, and the engine and road roll of the countdown
inline bool RumbleIsAudible(RumbleGameState state) { return state == kRumbleDriving || state == kRumbleCountdown; }

// Car snapshot: what the game layer read from the player's car this tick. Zero-initialise and fill what is known.
struct RumbleCarSnapshot {
  RumbleGameState state;
  float           speed;      // m/s
  float           gas;        // 0-1
  float           brake;      // 0-1
  float           handBrake;  // 0-1
  float           rpm;
  int             gear;
  bool            nosEngaged;  // NOS burning (sustain texture); the kick comes from RumbleEvents::nosEngage
  int             nWheels;
  bool            onGround[RUMBLE_MAX_WHEELS];
  float           load[RUMBLE_MAX_WHEELS];
  float           slip[RUMBLE_MAX_WHEELS];     // m/s, signed: + wheelspin, - braking
  float           skid[RUMBLE_MAX_WHEELS];     // m/s, lateral
  float           cornering;  // 0-1: share of the car's weight shifted across to one side; 0 driving straight
  int             surface[RUMBLE_MAX_WHEELS];  // index into the surface table (RumbleEffects::SetSurfaceTable), -1 none
  float           maxRpm;  // full scale of the rev range (the rev gauge's top); 0 = unknown, no engine texture
  bool            dragRace;  // a drag race: no redline hint, the shift-timing cue is the shift signal there
};

enum RumbleShiftCue {
  kShiftCueNone,
  kShiftCuePerfect,
  kShiftCueMiss,
};

// Detected events: what the game's detectors inferred this tick. Strengths are 0-1; with several of one kind in a
// tick, pass the strongest.
struct RumbleEvents {
  float          impact;        // hit (walls, cars, props); 0 = none
  float          landing;       // landing or bottoming out, a Surface effect; 0 = none
  bool           bump;          // kerb or bump knock
  float          bumpStrength;  // 0-1, how hard the bump was (a 0 bump still knocks)
  float          scrapeSpeed;   // m/s of sliding contact this tick; 0 = none
  bool           gearShift;     // a gear change started
  bool           nosEngage;     // NOS just engaged
  RumbleShiftCue shiftCue;      // drag shift timing (Perfect / Miss)
};

// motor and trigger levels, 0-65535 each
struct RumbleLevels {
  int left;   // low frequency (heavy) motor
  int right;  // high frequency (light) motor
  int leftTrigger;
  int rightTrigger;
};

// --- effect building blocks ---

// ducking: textures drop to this level while an impact pulse is playing
const float RUMBLE_DUCK_LEVEL     = 0.3f;
const float RUMBLE_DUCK_THRESHOLD = 0.05f;
// fatigue fade: a texture running longer than FATIGUE_START seconds fades to FATIGUE_FLOOR over FATIGUE_RAMP seconds,
// and recovers once it has been quiet for FATIGUE_RESET seconds. Pulses never fade. The fade stops at the motor floor:
// a texture that plays above the floor unfaded is never silenced by the fade alone (RumbleMixer::Resolve).
const float RUMBLE_FATIGUE_START = 3.0f;
const float RUMBLE_FATIGUE_RAMP  = 5.0f;
const float RUMBLE_FATIGUE_FLOOR = 0.6f;
const float RUMBLE_FATIGUE_RESET = 2.5f;
// motor floor: below it a motor barely spins, so the mixer plays 0 instead. Heavy (left) motor, light (right) motor,
// as fractions of full, from the calibration tool (ticket 01): on the maintainer's pad both motors make sound from 2 %,
// the heavy one is a clear rumble from 10 %, and the light one shimmers below about 20 %, which is the faint hiss the
// engine shimmer wants, so its floor stays at 8 %. The triggers have no floor.
const float RUMBLE_MOTOR_FLOOR[2] = {0.10f, 0.08f};

// heavy motor, light motor, right impulse trigger, length in seconds
struct RumbleShiftFeel {
  float fLeft;
  float fRight;
  float fTrigger;
  float fTime;
  float fFloor;  // where the knock has decayed to when it cuts off
};
const RumbleShiftFeel RumbleShiftFeels[kShiftPresetCount] = {
    {0.0f, 0.0f, 0.0f, 0.0f, 0.0f},     // off
    {0.0f, 0.0f, 0.3f, 0.1f, 0.6f},     // low: the trigger only
    {0.0f, 0.35f, 0.6f, 0.12f, 0.6f},   // medium: a crisp light-motor tick, no heavy thud; still felt without trigger motors
    {0.9f, 0.45f, 0.9f, 0.16f, 0.6f},   // strong
    {1.0f, 1.0f, 1.0f, 0.22f, 0.8f},    // max
};

inline const RumbleShiftFeel& RumbleGetShiftFeel(int preset) {
  if (preset < 0) preset = 0;
  if (preset >= kShiftPresetCount) preset = kShiftPresetCount - 1;
  return RumbleShiftFeels[preset];
}

// pulse envelopes (time in seconds, value 0-255)
struct RumbleEnvelopePoint {
  float fTime;
  float fValue;
};

// shift timing cues (not from the console code): Perfect = light double tap, Miss = rough buzz
const RumbleEnvelopePoint PerfectShiftPoints[] = {{0.0f, 255.0f}, {0.07f, 255.0f}, {0.07f, 0.0f}, {0.13f, 0.0f}, {0.13f, 255.0f}, {0.2f, 255.0f}, {0.2f, 0.0f}};
const RumbleEnvelopePoint MissShiftPoints[]    = {{0.0f, 255.0f}, {0.15f, 180.0f}, {0.15f, 0.0f}};
// the same cues on the right trigger: Perfect = one crisp tick, Miss = two
const RumbleEnvelopePoint TriggerPerfectPoints[] = {{0.0f, 255.0f}, {0.03f, 255.0f}, {0.03f, 0.0f}};
const RumbleEnvelopePoint TriggerMissPoints[]    = {{0.0f, 255.0f}, {0.025f, 255.0f}, {0.025f, 0.0f}, {0.085f, 0.0f}, {0.085f, 255.0f}, {0.11f, 255.0f}, {0.11f, 0.0f}};
// impact and landing pulse (not from the console code, ADR 0003): a full heavy-motor punch that is over by 0.3 s, so the
// heavy motor never drags through a mushy fade, and a short light-motor rattle as the tail
const RumbleEnvelopePoint ImpactPunchPoints[]  = {{0.0f, 255.0f}, {0.12f, 255.0f}, {0.3f, 0.0f}};
const RumbleEnvelopePoint ImpactRattlePoints[] = {{0.0f, 255.0f}, {0.05f, 200.0f}, {0.12f, 110.0f}, {0.55f, 0.0f}};
// kerb / bump thump (not from the console code): one sharp knock per wheel, so crossing a kerb gives the natural front-rear double knock
const RumbleEnvelopePoint BumpPoints[] = {{0.0f, 255.0f}, {0.04f, 255.0f}, {0.12f, 0.0f}};
// where the heavy motor joins: an impact or landing above RUMBLE_HIT_HEAVY_MIN is a proper hit and gets the heavy
// punch. A bump needs more than RUMBLE_BUMP_HEAVY_MIN, above the strongest kerb knock (the kerb detector sends at most
// 0.8, at racing speed), so a kerb strip ticks the light motor only and never machine-guns the heavy one; road hits
// hard enough to matter arrive as landings (a load spike after time in the air) and take the hit gate.
const float RUMBLE_HIT_HEAVY_MIN  = 0.4f;
const float RUMBLE_BUMP_HEAVY_MIN = 0.85f;

// PS2 surface wave record (FFBWaveRecord), one per channel: 0 left low, 1 left high, 2 right low, 3 right high.
// Between x_min and x_max the wave's frequency, amplitude and offset are lerped from the _min to the _max values.
struct RumbleWaveRecord {
  float fFrequencyMin, fAmplitudeMin, fOffsetMin, fXMin;
  float fFrequencyMax, fAmplitudeMax, fOffsetMax, fXMax;
};

// a surface's rumble waves: one entry of the table the game layer hands to RumbleEffects::SetSurfaceTable
struct RumbleSurfaceWaves {
  RumbleWaveRecord roll[4];       // road roll, x = car speed (m/s)
  int              rollChannels;  // 0 = no roll wave, 1 = channel 0 only, 4 = all
  RumbleWaveRecord skid[4];       // tyre skid, x = lateral speed (m/s)
  int              skidChannels;
  RumbleWaveRecord grip[4];       // tyres working in a corner, x = tyre feel 0-1 (RumbleEffects::MixTyres)
  int              gripChannels;
};

// one surface wave effect (road roll or skid): each channel keeps the strongest wheel's parameters for the tick
struct RumbleWave {
  float fPhase[4];
  float fFrequency[4];
  float fAmplitude[4];
  float fOffset[4];

  void Begin() {
    for (int ch = 0; ch < 4; ch++) fFrequency[ch] = fAmplitude[ch] = fOffset[ch] = 0.0f;
  }

  void Add(const RumbleWaveRecord* records, int channels, float x) {
    for (int ch = 0; ch < channels && ch < 4; ch++) {
      const RumbleWaveRecord* w = &records[ch];
      if (x < w->fXMin || !(w->fXMin < w->fXMax)) continue;
      float t = (x - w->fXMin) / (w->fXMax - w->fXMin);
      if (t > 1.0f) t = 1.0f;
      float freq = w->fFrequencyMin + (w->fFrequencyMax - w->fFrequencyMin) * t;
      float amp  = w->fAmplitudeMin + (w->fAmplitudeMax - w->fAmplitudeMin) * t;
      float off  = w->fOffsetMin + (w->fOffsetMax - w->fOffsetMin) * t;
      if (freq > fFrequency[ch]) fFrequency[ch] = freq;
      if (amp > fAmplitude[ch]) fAmplitude[ch] = amp;
      if (off > fOffset[ch]) fOffset[ch] = off;
    }
  }

  // advances the phases and returns the left / right motor values (0-1)
  void Sample(float dt, float& left, float& right) {
    float v[4];
    for (int ch = 0; ch < 4; ch++) {
      fPhase[ch] += fFrequency[ch] * dt;
      fPhase[ch] -= floorf(fPhase[ch]);
      v[ch] = fOffset[ch] + fAmplitude[ch] * sinf(6.2831853f * fPhase[ch]);
      if (v[ch] < 0.0f) v[ch] = 0.0f;
    }
    left  = v[0] + v[1];
    right = v[2] + v[3];
    if (left > 1.0f) left = 1.0f;
    if (right > 1.0f) right = 1.0f;
  }
};

const float RUMBLE_SURFACE_WAVE_SCALE = 0.4f;  // console wave data is authored for a single big motor
const float RUMBLE_ROAD_FULL_SPEED    = 5.0f;  // m/s: the road roll fades in from nothing at a standstill to full here
const float RUMBLE_SKID_WAVE_SCALE    = 0.35f;
const float RUMBLE_LOCKUP_MIN_SLIP    = 3.0f;  // m/s of braking slip
const float RUMBLE_LOCKUP_FULL_SLIP   = 15.0f;
const float RUMBLE_SPIN_MIN_SLIP      = 3.0f;  // m/s of wheelspin
const float RUMBLE_SPIN_FULL_SLIP     = 20.0f;
const float RUMBLE_SLIDE_MIN_SKID     = 2.0f;  // m/s of lateral tyre speed
const float RUMBLE_SLIDE_FULL_SKID    = 20.0f;
// engine on the grid (not in MW; the GC EngineRev takes rpm / redline over 0.3-0.9): the engine running during the
// countdown, light motor only, clear of its floor at idle, growing when the player revs on the grid, always well under
// the gear knock. The heavy motor sits it out: a level strong enough to clear the heavy floor would be a wobble, not a
// hum (ADR 0003).
const float RUMBLE_ENGINE_LOW_REVS  = 0.3f;   // share of the rev range where it starts to grow
const float RUMBLE_ENGINE_HIGH_REVS = 0.9f;   // and where it is at its strongest
const float RUMBLE_ENGINE_IDLE      = 0.14f;  // light motor at idle
const float RUMBLE_ENGINE_TOP       = 0.22f;  // light motor at RUMBLE_ENGINE_HIGH_REVS and above
// a stopped car is silent: no redline hint, and the tyre feel fades out towards a standstill
const float RUMBLE_STOPPED_SPEED = 1.0f;  // m/s
// tyre feel: the tyres working in a corner, the only steady feel on smooth road. Driving straight plays nothing, on
// or off the gas; the user found every steady engine and road texture there too strong (2026-10-18) and asked for
// feedback from the tyres instead: "if tyres are little bit in the use like turning etc it would vibrate". It follows
// how much of the car's weight has moved across to one side (RumbleCarSnapshot::cornering): on the first drives a
// straight sat at 0-0.03, weaving and gentle bends at 0.1-0.3, proper corners at 0.5 and over. Light motor only (ADR
// 0003), and each surface has its own grain, so a change of tarmac is felt (RumbleSurfaceWaves::grip).
const float RUMBLE_GRIP_START      = 0.12f;  // cornering share where the tyre feel starts
const float RUMBLE_GRIP_FULL       = 0.7f;   // and where it is at its strongest
const float RUMBLE_GRIP_FULL_SPEED = 8.0f;   // m/s; slower than this it fades out towards RUMBLE_STOPPED_SPEED
const float RUMBLE_GRIP_ATTACK     = 0.12f;  // s to build from nothing to full
const float RUMBLE_GRIP_RELEASE    = 0.25f;  // s to fade from full to nothing once the car straightens
// redline hint (ADR 0003): near the top of the revs the engine grows above the shimmer, light motor only, towards the
// top so it says "shift now"; silent in drag races, where the shift-timing cue is the signal, and in a stopped car
// (revving at the lights, a burnout), where there is nothing to shift for
const float RUMBLE_REDLINE_REVS      = 0.85f;  // share of the rev range where the hint starts
const float RUMBLE_REDLINE_LOW       = 0.12f;  // light motor at RUMBLE_REDLINE_REVS, clear of its floor
const float RUMBLE_REDLINE_TOP       = 0.25f;  // light motor at the top of the range

inline float RumbleClamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

// from `low` at x = `from` to `high` at x = `to`, held at either end
inline float RumbleLerpRange(float x, float from, float to, float low, float high) {
  return low + (high - low) * RumbleClamp01((x - from) / (to - from));
}

// PS2 InputEffectState ramp: starts at amplitude, falls linearly to the floor over its time, then cuts to 0
struct RumbleRamp {
  float fTime;
  float fMaxTime;
  float fAmplitude;
  float fFloor;

  void Start(float amplitude, float floor, float time) {
    fTime      = time;
    fMaxTime   = time;
    fAmplitude = amplitude;
    fFloor     = floor;
  }

  void Stop() { fTime = 0.0f; }

  void Advance(float dt) {
    if (fTime > 0.0f) fTime -= dt;
  }

  float GetValue() const {
    if (fTime <= 0.0f || fMaxTime <= 0.0f) return 0.0f;
    return fFloor + (fAmplitude - fFloor) * fTime / fMaxTime;
  }
};

struct RumblePulse {
  const RumbleEnvelopePoint* pPoints;
  int                        nPoints;
  float                      fTime;
  float                      fAmplitude;

  void Start(const RumbleEnvelopePoint* points, int count, float amplitude) {
    // don't let a weak hit cut off a stronger one that is still playing
    if (pPoints && GetValue() >= amplitude * (points[0].fValue / 255.0f)) return;
    pPoints    = points;
    nPoints    = count;
    fTime      = 0.0f;
    fAmplitude = amplitude;
  }

  void Advance(float dt) {
    if (!pPoints) return;
    fTime += dt;
    if (fTime >= pPoints[nPoints - 1].fTime) pPoints = 0;
  }

  // 0-1, linear interpolation between envelope points
  float GetValue() const {
    if (!pPoints) return 0.0f;
    int i = 0;
    while (i < nPoints - 1 && fTime >= pPoints[i + 1].fTime) i++;
    if (i >= nPoints - 1) return 0.0f;
    float t = (fTime - pPoints[i].fTime) / (pPoints[i + 1].fTime - pPoints[i].fTime);
    return fAmplitude * (pPoints[i].fValue + (pPoints[i + 1].fValue - pPoints[i].fValue) * t) / 255.0f;
  }
};

// running time of a texture, for the fatigue fade
struct RumbleTextureState {
  float fActiveTime;
  float fQuietTime;

  float Update(bool active, float dt) {
    if (active) {
      fActiveTime += dt;
      fQuietTime = 0.0f;
    } else {
      fQuietTime += dt;
      if (fQuietTime >= RUMBLE_FATIGUE_RESET) fActiveTime = 0.0f;
    }
    if (fActiveTime <= RUMBLE_FATIGUE_START) return 1.0f;
    float t = (fActiveTime - RUMBLE_FATIGUE_START) / RUMBLE_FATIGUE_RAMP;
    if (t > 1.0f) t = 1.0f;
    return 1.0f - (1.0f - RUMBLE_FATIGUE_FLOOR) * t;
  }
};

// collects every effect's motor values for one tick and resolves them to the final motor output
struct RumbleMixer {
  const RumbleSettings* pSettings;
  float                 fDt;
  float                 fPulse[2];
  float                 fTexture[2];
  float                 fUnfaded[2];  // the textures as they would play without the fatigue fade
  bool                  bImpactPlaying;

  void Begin(const RumbleSettings& settings, float dt) {
    pSettings      = &settings;
    fDt            = dt;
    fPulse[0]      = fPulse[1] = 0.0f;
    fTexture[0]    = fTexture[1] = 0.0f;
    fUnfaded[0]    = fUnfaded[1] = 0.0f;
    bImpactPlaying = false;
  }

  void AddPulse(RumbleCategory category, float left, float right) {
    float scale = pSettings->category[category];
    if (category == kRumbleImpacts && (left > RUMBLE_DUCK_THRESHOLD || right > RUMBLE_DUCK_THRESHOLD) && scale > 0.0f) bImpactPlaying = true;
    if (left * scale > fPulse[0]) fPulse[0] = left * scale;
    if (right * scale > fPulse[1]) fPulse[1] = right * scale;
  }

  void AddTexture(RumbleCategory category, RumbleTextureState& state, float left, float right) {
    float fatigue = state.Update(left > 0.0f || right > 0.0f, fDt);
    float scale   = pSettings->category[category];
    if (left * scale > fUnfaded[0]) fUnfaded[0] = left * scale;
    if (right * scale > fUnfaded[1]) fUnfaded[1] = right * scale;
    scale *= fatigue;
    if (left * scale > fTexture[0]) fTexture[0] = left * scale;
    if (right * scale > fTexture[1]) fTexture[1] = right * scale;
  }

  // 0-1 times the scale, to 0-65535
  static int ToMotor(float value, float scale) {
    float v = value * scale;
    if (!(v > 0.0f)) return 0;  // also NaN
    if (v >= 1.0f) return 65535;
    return (int)(v * 65535.0f);
  }

  void Resolve(int& leftMotor, int& rightMotor) const {
    float duck     = bImpactPlaying ? RUMBLE_DUCK_LEVEL : 1.0f;
    float scale[2] = {pSettings->intensity * pSettings->leftMotorScale, pSettings->intensity * pSettings->rightMotorScale};
    bool  swap     = pSettings->swapMotors;
    int   motor[2];
    for (int ch = 0; ch < 2; ch++) {
      // the floor belongs to the physical motor the level ends up on, after the swap
      int floor   = ToMotor(RUMBLE_MOTOR_FLOOR[swap ? 1 - ch : ch], 1.0f);
      int texture = ToMotor(fTexture[ch] * duck, scale[ch]);
      // the fatigue fade lowers a texture no further than the floor: one that plays unfaded stays felt, while one
      // fading out on its own still cuts to 0 once it passes under the floor
      if (texture < floor && ToMotor(fUnfaded[ch] * duck, scale[ch]) >= floor) texture = floor;
      int pulse = ToMotor(fPulse[ch], scale[ch]);
      motor[ch] = ApplyFloor(pulse > texture ? pulse : texture, floor);
    }
    leftMotor  = motor[swap ? 1 : 0];
    rightMotor = motor[swap ? 0 : 1];
  }

  // under the floor plays as nothing; at or above it the level passes unchanged
  static int ApplyFloor(int motor, int floor) { return motor < floor ? 0 : motor; }
};

// --- the effects: car snapshot + detected events + time + settings in, motor and trigger levels out ---

class RumbleEffects {
 public:
  RumbleEffects() : mSurfaces(0), mSurfaceCount(0), m() {}

  // per-surface waves, indexed by RumbleCarSnapshot::surface; the table must outlive the effects
  void SetSurfaceTable(const RumbleSurfaceWaves* table, int count) {
    mSurfaces     = table;
    mSurfaceCount = table ? count : 0;
  }

  // stops every running effect; the next Update starts a fresh clock
  void Reset() { m = State(); }

  // one tick. now: seconds on any steady clock (the step is clamped to 0.1 s).
  RumbleLevels Update(const RumbleCarSnapshot& car, const RumbleEvents& events, double now, const RumbleSettings& settings) {
    RumbleLevels out  = {0, 0, 0, 0};
    bool         live = RumbleIsAudible(car.state);
    if (!settings.enabled || !live) {
      Reset();
      return out;
    }

    float dt = 0.0f;
    if (m.bHasTime) {
      dt = (float)(now - m.fLastTime);
      if (dt < 0.0f) dt = 0.0f;
      if (dt > 0.1f) dt = 0.1f;
    }
    m.fLastTime = now;
    m.bHasTime  = true;

    Advance(dt);
    const RumbleShiftFeel& shift     = RumbleGetShiftFeel(DragShiftPreset(car, settings.gearShift));
    bool                   countdown = car.state == kRumbleCountdown;
    if (!countdown) StartEvents(car, events, shift);
    if (!car.nosEngaged) m.NOSKick.Stop();

    // scrape: sliding contacts keep it alive, it fades quickly once they stop
    float scrapeSpeed  = countdown ? 0.0f : events.scrapeSpeed;
    float scrapeTarget = scrapeSpeed > 1.0f ? RumbleClamp01((scrapeSpeed - 1.0f) / 20.0f) : 0.0f;
    m.fScrapeLevel     = scrapeTarget > m.fScrapeLevel ? scrapeTarget : m.fScrapeLevel - dt / 0.15f;
    if (m.fScrapeLevel < 0.0f) m.fScrapeLevel = 0.0f;

    m.Mixer.Begin(settings, dt);
    if (!countdown) {
      m.Mixer.AddPulse(kRumbleImpacts, m.PulseLeft.GetValue(), m.PulseRight.GetValue());
      m.Mixer.AddTexture(kRumbleImpacts, m.ScrapeTexture, 0.0f, m.fScrapeLevel * 0.4f);  // grinding, not hitting: light only

      m.Mixer.AddPulse(kRumbleSurface, m.BumpLeft.GetValue(), m.BumpRight.GetValue());
      m.Mixer.AddPulse(kRumbleSurface, m.LandingLeft.GetValue(), m.LandingRight.GetValue());
      MixTyres(car, dt);

      m.Mixer.AddPulse(kRumbleCar, m.NOSKick.GetValue(), m.NOSKick.GetValue() * 0.3f);
      // the kick is a heavy pulse; the sustain is a texture, so light only
      m.Mixer.AddTexture(kRumbleCar, m.NOSTexture, 0.0f, car.nosEngaged ? 0.30f : 0.0f);
      m.Mixer.AddPulse(kRumbleCar, m.ShiftTick.GetValue() * shift.fLeft, m.ShiftTick.GetValue() * shift.fRight);
      m.Mixer.AddPulse(kRumbleCar, m.ShiftCueLeft.GetValue(), m.ShiftCueRight.GetValue());
    }
    // the road roll also plays in the countdown, but it fades out at a standstill, so on the grid it is silent
    MixSurfaces(car, dt);

    // the countdown plays only these: the road roll above and the engine (spec, game-state rules)
    MixEngine(car);

    m.Mixer.Resolve(out.left, out.right);
    float leftTrigger = 0.0f, rightTrigger = 0.0f;
    MixTriggers(car, settings, shift, dt, leftTrigger, rightTrigger);
    out.leftTrigger  = RumbleMixer::ToMotor(leftTrigger, 1.0f);
    out.rightTrigger = RumbleMixer::ToMotor(rightTrigger, 1.0f);
    return out;
  }

 private:
  void Advance(float dt) {
    m.PulseLeft.Advance(dt);
    m.PulseRight.Advance(dt);
    m.LandingLeft.Advance(dt);
    m.LandingRight.Advance(dt);
    m.BumpLeft.Advance(dt);
    m.BumpRight.Advance(dt);
    m.ShiftCueLeft.Advance(dt);
    m.ShiftCueRight.Advance(dt);
    m.TriggerCue.Advance(dt);
    m.NOSKick.Advance(dt);
    m.ShiftTick.Advance(dt);
  }

  // PS2 InputEffectState values unless noted
  void StartEvents(const RumbleCarSnapshot& car, const RumbleEvents& e, const RumbleShiftFeel& shift) {
    if (e.impact > 0.0f) StartHit(m.PulseLeft, m.PulseRight, e.impact);
    if (e.landing > 0.0f) StartHit(m.LandingLeft, m.LandingRight, e.landing);
    if (e.bump) {
      // every bump ticks the light motor; the heavy motor joins only for hard ones, so a kerb strip doesn't machine-gun it
      float bump     = RumbleClamp01(e.bumpStrength);
      float strength = 0.35f + 0.65f * bump;
      m.BumpRight.Start(BumpPoints, _countof(BumpPoints), strength * 0.5f);
      if (bump > RUMBLE_BUMP_HEAVY_MIN) m.BumpLeft.Start(BumpPoints, _countof(BumpPoints), strength * 0.8f);
    }
    if (e.nosEngage && car.nosEngaged) m.NOSKick.Start(1.0f, 0.5f, 0.5f);                   // PS2: 2 s, shortened
    if (e.gearShift && shift.fTime > 0.0f) m.ShiftTick.Start(1.0f, shift.fFloor, shift.fTime);  // PS2 uses 0.4 for 0.5 s
    if (e.shiftCue == kShiftCuePerfect) {
      m.ShiftCueRight.Start(PerfectShiftPoints, _countof(PerfectShiftPoints), 0.4f);
      m.TriggerCue.Start(TriggerPerfectPoints, _countof(TriggerPerfectPoints), 0.35f);
    } else if (e.shiftCue == kShiftCueMiss) {
      m.ShiftCueLeft.Start(MissShiftPoints, _countof(MissShiftPoints), 0.35f);
      m.ShiftCueRight.Start(MissShiftPoints, _countof(MissShiftPoints), 0.5f);
      m.TriggerCue.Start(TriggerMissPoints, _countof(TriggerMissPoints), 0.25f);
    }
  }

  // the shifts are what a drag race is about, so there the default light tick becomes the strong knock with the
  // heavy motor; the other presets stay as chosen
  static int DragShiftPreset(const RumbleCarSnapshot& car, int preset) {
    return car.dragRace && preset == kShiftMedium ? kShiftStrong : preset;
  }

  // impact or landing: the light-motor rattle always, the heavy punch only for proper hits
  static void StartHit(RumblePulse& heavy, RumblePulse& light, float strength) {
    strength = RumbleClamp01(strength);
    light.Start(ImpactRattlePoints, _countof(ImpactRattlePoints), strength);
    if (strength > RUMBLE_HIT_HEAVY_MIN) heavy.Start(ImpactPunchPoints, _countof(ImpactPunchPoints), strength);
  }

  const RumbleSurfaceWaves* SurfaceOf(const RumbleCarSnapshot& car, int wheel) const {
    int id = car.surface[wheel];
    return id >= 0 && id < mSurfaceCount ? &mSurfaces[id] : 0;
  }

  static int Wheels(const RumbleCarSnapshot& car) { return car.nWheels < RUMBLE_MAX_WHEELS ? car.nWheels : RUMBLE_MAX_WHEELS; }

  // road roll from each grounded wheel's surface; a stopped car has no road to feel, so it fades out at a standstill
  void MixSurfaces(const RumbleCarSnapshot& car, float dt) {
    m.RoadWave.Begin();
    for (int i = 0; i < Wheels(car); i++) {
      const RumbleSurfaceWaves* surface = SurfaceOf(car, i);
      if (surface && car.onGround[i]) m.RoadWave.Add(surface->roll, surface->rollChannels, car.speed);
    }
    float roadLeft, roadRight;
    m.RoadWave.Sample(dt, roadLeft, roadRight);
    float scale = RUMBLE_SURFACE_WAVE_SCALE * RumbleClamp01(car.speed / RUMBLE_ROAD_FULL_SPEED);
    m.Mixer.AddTexture(kRumbleSurface, m.RoadTexture, roadLeft * scale, roadRight * scale);
  }

  // engine: a Car texture on the light motor only. Driving, the redline hint near the top of the revs in a moving car;
  // anything lower plays nothing, so a straight is calm on or off the gas. In the countdown it is the engine running on
  // the grid, and in a drag race it keeps playing that hum for the whole run, so each gear builds with the revs and
  // drops at the shift (a drag race is all straight, where nothing else plays). Off when the engine isn't turning or
  // the range is unknown.
  void MixEngine(const RumbleCarSnapshot& car) {
    float light = 0.0f;
    if (car.rpm > 0.0f && car.maxRpm > 0.0f) {
      float share = car.rpm / car.maxRpm;
      bool  drag  = car.dragRace && car.speed >= RUMBLE_STOPPED_SPEED;
      if (car.state == kRumbleCountdown || drag)
        light = RumbleLerpRange(share, RUMBLE_ENGINE_LOW_REVS, RUMBLE_ENGINE_HIGH_REVS, RUMBLE_ENGINE_IDLE, RUMBLE_ENGINE_TOP);
      else if (car.speed >= RUMBLE_STOPPED_SPEED && !car.dragRace && share >= RUMBLE_REDLINE_REVS)
        light = RumbleLerpRange(share, RUMBLE_REDLINE_REVS, 1.0f, RUMBLE_REDLINE_LOW, RUMBLE_REDLINE_TOP);
    }
    m.Mixer.AddTexture(kRumbleCar, m.EngineTexture, 0.0f, light);
  }

  // lockup, wheelspin and slides; adds their textures to the mixer
  void MixTyres(const RumbleCarSnapshot& car, float dt) {
    int   wheels = Wheels(car);
    float lockup = 0.0f, spin = 0.0f;
    if (car.speed > 3.0f) {
      bool braking = car.brake > 0.3f || car.handBrake > 0.3f;
      for (int i = 0; i < wheels; i++) {
        if (!car.onGround[i]) continue;
        float slip = car.slip[i];
        if (braking && -slip > RUMBLE_LOCKUP_MIN_SLIP) {
          float l = RumbleClamp01((-slip - RUMBLE_LOCKUP_MIN_SLIP) / (RUMBLE_LOCKUP_FULL_SLIP - RUMBLE_LOCKUP_MIN_SLIP));
          if (l > lockup) lockup = l;
        }
        if (car.gas > 0.3f && slip > RUMBLE_SPIN_MIN_SLIP) {
          float s = RumbleClamp01((slip - RUMBLE_SPIN_MIN_SLIP) / (RUMBLE_SPIN_FULL_SLIP - RUMBLE_SPIN_MIN_SLIP));
          if (s > spin) spin = s;
        }
      }
    } else if (car.gas > 0.3f) {
      // burnout from standstill
      for (int i = 0; i < wheels; i++) {
        float s = RumbleClamp01((car.slip[i] - RUMBLE_SPIN_MIN_SLIP) / (RUMBLE_SPIN_FULL_SLIP - RUMBLE_SPIN_MIN_SLIP));
        if (s > spin) spin = s;
      }
    }

    // The tyre textures are continuous, so they stay off the heavy motor (ADR 0003): the light motor and the triggers
    // carry them.
    // lockup: a tyre juddering against the road, a light-motor buzz (the left trigger pulses it, MixTriggers)
    m.Mixer.AddTexture(kRumbleTyres, m.LockupTexture, 0.0f, lockup > 0.0f ? 0.25f + 0.35f * lockup : 0.0f);
    // wheelspin: smooth light-motor whirr
    m.Mixer.AddTexture(kRumbleTyres, m.SpinTexture, 0.0f, spin > 0.0f ? 0.15f + 0.3f * spin : 0.0f);

    // slides: a light hiss, and the per-surface skid wave (front wheels x0.25 like the PS2) on the light motor too,
    // whichever is stronger; the wave data is authored for a single big motor, so its heavy channels play here
    float skid = 0.0f;
    m.SkidWave.Begin();
    for (int i = 0; i < wheels; i++) {
      float s = fabsf(car.skid[i]) * (i < 2 ? 0.25f : 1.0f);
      if (s > skid) skid = s;
      const RumbleSurfaceWaves* surface = SurfaceOf(car, i);
      if (surface) m.SkidWave.Add(surface->skid, surface->skidChannels, s);
    }
    float waveLeft, waveRight;
    m.SkidWave.Sample(dt, waveLeft, waveRight);
    float slide = RumbleClamp01((skid - RUMBLE_SLIDE_MIN_SKID) / (RUMBLE_SLIDE_FULL_SKID - RUMBLE_SLIDE_MIN_SKID));
    float hiss  = slide > 0.0f ? 0.05f + 0.15f * slide : 0.0f;
    float wave  = (waveLeft > waveRight ? waveLeft : waveRight) * RUMBLE_SKID_WAVE_SCALE;
    m.Mixer.AddTexture(kRumbleTyres, m.SlideTexture, 0.0f, wave > hiss ? wave : hiss);

    // tyre feel: the cornering load, smoothed so weaving doesn't flicker, played through each grounded wheel's grip
    // wave; it grows from under the light floor, so it eases in and out
    float grip = RumbleClamp01((car.cornering - RUMBLE_GRIP_START) / (RUMBLE_GRIP_FULL - RUMBLE_GRIP_START)) *
                 RumbleClamp01((car.speed - RUMBLE_STOPPED_SPEED) / (RUMBLE_GRIP_FULL_SPEED - RUMBLE_STOPPED_SPEED));
    if (grip > m.fGrip) {
      m.fGrip += dt / RUMBLE_GRIP_ATTACK;
      if (m.fGrip > grip) m.fGrip = grip;
    } else {
      m.fGrip -= dt / RUMBLE_GRIP_RELEASE;
      if (m.fGrip < grip) m.fGrip = grip;
    }
    m.GripWave.Begin();
    for (int i = 0; m.fGrip > 0.0f && i < wheels; i++) {
      const RumbleSurfaceWaves* surface = SurfaceOf(car, i);
      if (surface && car.onGround[i]) m.GripWave.Add(surface->grip, surface->gripChannels, m.fGrip);
    }
    float gripLeft, gripRight;
    m.GripWave.Sample(dt, gripLeft, gripRight);
    // the smooth level under the grain decides on or off, so the grain never chops it on and off around the floor
    float smooth = m.GripWave.fOffset[2] + m.GripWave.fOffset[3];
    if (smooth < RUMBLE_MOTOR_FLOOR[1])
      gripRight = 0.0f;
    else if (gripRight < RUMBLE_MOTOR_FLOOR[1])
      gripRight = RUMBLE_MOTOR_FLOOR[1];
    m.Mixer.AddTexture(kRumbleTyres, m.GripTexture, 0.0f, gripRight);

    m.fLockupLevel = lockup;
    m.fSpinLevel   = spin;
    m.fSlideLevel  = slide;
  }

  // pedal coupling: off with the pedal (nearly) released, so a resting finger feels no phantom buzz
  static float PedalGain(float pedal, float gate, bool scaling) {
    if (pedal < gate) return 0.0f;
    if (!scaling) return 1.0f;
    return 0.35f + 0.65f * powf(pedal, 0.7f);
  }

  // continuous trigger textures get the same fatigue fade as the motor textures
  static float TriggerTexture(RumbleTextureState& state, float value, float dt) { return value * state.Update(value > 0.0f, dt); }

  // Forza layout: LT = braking slip, RT = throttle slip, plus the shift knock and cues on RT.
  // Each trigger takes the strongest effect, never the sum.
  void MixTriggers(const RumbleCarSnapshot& car, const RumbleSettings& settings, const RumbleShiftFeel& shift, float dt, float& leftTrigger,
                   float& rightTrigger) {
    bool  countdown   = car.state == kRumbleCountdown;
    float tyres       = settings.category[kRumbleTyres];
    float carScale    = settings.category[kRumbleCar];
    bool  scaling     = settings.triggerPedalScaling;
    float lockupLevel = countdown ? 0.0f : m.fLockupLevel;
    float spinLevel   = countdown ? 0.0f : m.fSpinLevel;
    float slideLevel  = countdown ? 0.0f : m.fSlideLevel;

    // LT: lockup, ABS-style ~12 Hz on/off pulses (the trigger motors are quick enough), steady with a stutter when severe
    m.fTriggerLockupPhase += dt * 12.0f;
    m.fTriggerLockupPhase -= floorf(m.fTriggerLockupPhase);
    float lockup = 0.0f;
    if (lockupLevel > 0.0f) {
      bool  on    = m.fTriggerLockupPhase < 0.5f;
      float pulse = lockupLevel > 0.8f ? (on ? 1.0f : 0.8f) : (on ? 1.0f : 0.0f);
      lockup      = (0.2f + 0.4f * lockupLevel) * pulse * PedalGain(car.brake, 0.05f, scaling);
    }
    float lockupFatigue = m.TriggerLockupTexture.Update(lockupLevel > 0.0f && car.brake >= 0.05f, dt);
    leftTrigger         = lockup * lockupFatigue * tyres;

    // RT: wheelspin with an ~11 Hz grain so it reads differently from the lockup pulses
    m.fSpinPhase += dt * 11.0f;
    m.fSpinPhase -= floorf(m.fSpinPhase);
    float throttle = PedalGain(car.gas, 0.1f, scaling);
    float spin     = spinLevel > 0.0f ? (0.15f + 0.35f * spinLevel) * (1.0f + 0.2f * sinf(6.2831853f * m.fSpinPhase)) * throttle : 0.0f;
    float slide    = slideLevel > 0.0f ? (0.1f + 0.2f * slideLevel) * throttle : 0.0f;  // power-on slides only
    float nos      = car.nosEngaged ? 0.12f * throttle : 0.0f;

    float right = TriggerTexture(m.TriggerSpinTexture, spin, dt) * tyres;
    float v     = TriggerTexture(m.TriggerSlideTexture, slide, dt) * tyres;
    if (v > right) right = v;
    v = TriggerTexture(m.TriggerNOSTexture, nos, dt) * carScale;
    if (v > right) right = v;
    v = m.ShiftTick.GetValue() * shift.fTrigger * carScale;
    if (v > right) right = v;
    v = m.TriggerCue.GetValue() * carScale;
    if (v > right) right = v;
    rightTrigger = countdown ? 0.0f : right;  // nothing on the triggers in the countdown: engine and road roll only

    leftTrigger *= settings.triggerIntensity;
    rightTrigger *= settings.triggerIntensity;
  }

  const RumbleSurfaceWaves* mSurfaces;
  int                       mSurfaceCount;

  // everything that Reset clears; plain data, so State() zeroes it
  struct State {
    bool               bHasTime;
    double             fLastTime;
    RumbleMixer        Mixer;
    RumblePulse        PulseLeft;  // impacts
    RumblePulse        PulseRight;
    RumblePulse        LandingLeft;  // a Surface effect
    RumblePulse        LandingRight;
    RumblePulse        BumpLeft;
    RumblePulse        BumpRight;
    RumblePulse        ShiftCueLeft;
    RumblePulse        ShiftCueRight;
    RumblePulse        TriggerCue;
    RumbleRamp         NOSKick;
    RumbleRamp         ShiftTick;
    float              fScrapeLevel;
    RumbleWave         RoadWave;
    RumbleWave         SkidWave;
    RumbleWave         GripWave;
    RumbleTextureState ScrapeTexture;
    RumbleTextureState RoadTexture;
    RumbleTextureState SlideTexture;
    RumbleTextureState GripTexture;
    RumbleTextureState LockupTexture;
    RumbleTextureState SpinTexture;
    RumbleTextureState NOSTexture;
    RumbleTextureState EngineTexture;
    float              fGrip;  // 0-1, the tyre feel smoothed
    float              fLockupLevel;  // 0-1, this tick
    float              fSpinLevel;
    float              fSlideLevel;
    float              fSpinPhase;
    float              fTriggerLockupPhase;  // LT pulses
    RumbleTextureState TriggerLockupTexture;
    RumbleTextureState TriggerSpinTexture;
    RumbleTextureState TriggerSlideTexture;
    RumbleTextureState TriggerNOSTexture;
  } m;
};

// --- output ---

const int    RUMBLE_MAX_PADS         = 4;      // XInput user slots
const double RUMBLE_WATCHDOG_TIMEOUT = 0.25;   // s without a tick before the watchdog stops the motors

// the Xbox motors have 101 levels (0-100 %); round 0-65535 values to them so near-identical values don't cost a call
inline int RumblePercentOf(int value) { return (value * 100 + 32767) / 65535; }
inline int RumbleRoundToPercent(int value) { return RumblePercentOf(value) * 65535 / 100; }

// whether output goes through the trigger backend (main motors and triggers) instead of plain XInput
inline bool RumbleUseTriggerPads(int mode, int padCount, bool steamPad) {
  if (mode == kTriggersAuto) return padCount == 1 && !steamPad;
  return mode == kTriggersOn && padCount > 0;
}

// The seam to the pads. The game's backend is XInput plus Windows.Gaming.Input (RumbleWin.h); tests use a fake.
class RumbleBackend {
 public:
  RumbleBackend() : stopGeneration(0) {}
  virtual ~RumbleBackend() {}

  // XInputSetState; false if the pad isn't connected. Values 0-65535.
  virtual bool SetMotors(int pad, int left, int right) = 0;
  // the trigger-capable pads (Windows.Gaming.Input gamepads); false if that API is unavailable
  virtual bool QueryTriggerPads(double now, int& count, bool& steamPad) = 0;
  // vibration on every trigger-capable pad, 0-1 each; a no-op if the API was never started
  virtual void SetTriggerPads(double leftMotor, double rightMotor, double leftTrigger, double rightTrigger) = 0;

  unsigned int stopGeneration;  // bumped whenever all pads are force-stopped, so every device resyncs
};

// Zeroes every pad. The XInput motors of all four slots are always zeroed, also when the output last went through the
// trigger backend, so the main motors stop at DLL detach on either path. fromDllMain: no Windows.Gaming.Input call,
// as WinRT must not run under the loader lock; the trigger motors stop when the process releases its gamepads.
inline void RumbleStopAllPads(RumbleBackend& backend, const RumbleSettings& settings, bool fromDllMain = false) {
  if (!settings.enabled) return;  // we never started anything
  for (int i = 0; i < RUMBLE_MAX_PADS; i++) backend.SetMotors(i, 0, 0);
  if (!fromDllMain) backend.SetTriggerPads(0, 0, 0, 0);
  backend.stopGeneration++;
}

// One player's rumble: the effects plus the output to the chosen pad, with the watchdog.
class RumbleDevice {
 public:
  explicit RumbleDevice(RumbleBackend& backend)
      : mBackend(backend),
        mPad(0),
        mLastLeft(0),
        mLastRight(0),
        mLastTriggerLeft(0),
        mLastTriggerRight(0),
        mOnTriggers(false),
        mStopped(true),
        mLastTick(0.0),
        mStopGeneration(backend.stopGeneration) {}

  // for RumbleEffects::SetSurfaceTable
  RumbleEffects& Effects() { return mEffects; }

  // one game tick: mix and send to pad (0-3)
  void Tick(const RumbleCarSnapshot& car, const RumbleEvents& events, double now, const RumbleSettings& settings, int pad) {
    if (!settings.enabled) return;
    RumbleLevels levels = mEffects.Update(car, events, now, settings);
    mLastTick           = now;
    mStopped            = false;
    Send(levels, pad, settings, now);
  }

  // call every frame from anywhere that keeps running: stops the motors if the game stopped ticking or lost focus
  void Watchdog(double now, bool appActive, const RumbleSettings& settings) {
    if (mStopped || !Playing()) return;
    if (!appActive || now - mLastTick > RUMBLE_WATCHDOG_TIMEOUT) Stop(now, settings);
  }

  // clears every effect and zeroes the pad; the next Tick starts afresh
  void Stop(double now, const RumbleSettings& settings) {
    if (!settings.enabled) return;
    mEffects.Reset();
    mStopped                 = true;
    const RumbleLevels zero  = {0, 0, 0, 0};
    Send(zero, mPad, settings, now);
  }

  // what the pad has now: the last values sent, -1 for one that isn't known (not sent yet, or waiting for a resend
  // after a disconnect or a path switch), and whether they went to the triggers path
  RumbleLevels Sent() const {
    RumbleLevels sent = {mLastLeft, mLastRight, mLastTriggerLeft, mLastTriggerRight};
    return sent;
  }
  bool SentToTriggers() const { return mOnTriggers; }

 private:
  bool Playing() const { return mLastLeft > 0 || mLastRight > 0 || mLastTriggerLeft > 0 || mLastTriggerRight > 0; }

  void Send(const RumbleLevels& levels, int pad, const RumbleSettings& settings, double now) {
    if (mStopGeneration != mBackend.stopGeneration) {
      // all pads got zeroed behind our back
      mStopGeneration = mBackend.stopGeneration;
      mLastLeft = mLastRight = mLastTriggerLeft = mLastTriggerRight = 0;
    }

    bool useTriggers = false;
    if (settings.impulseTriggers != kTriggersOff) {
      int  count = 0;
      bool steam = false;
      useTriggers = mBackend.QueryTriggerPads(now, count, steam) && RumbleUseTriggerPads(settings.impulseTriggers, count, steam);
    }
    if (useTriggers != mOnTriggers) {
      // switching paths: zero the one we leave so nothing sticks, and resend everything on the new one
      if (mOnTriggers)
        mBackend.SetTriggerPads(0, 0, 0, 0);
      else
        mBackend.SetMotors(mPad, 0, 0);
      mOnTriggers = useTriggers;
      mLastLeft = mLastRight = mLastTriggerLeft = mLastTriggerRight = -1;
    }

    int left  = RumbleRoundToPercent(levels.left);
    int right = RumbleRoundToPercent(levels.right);

    if (useTriggers) {
      int triggerLeft  = RumbleRoundToPercent(levels.leftTrigger);
      int triggerRight = RumbleRoundToPercent(levels.rightTrigger);
      if (left == mLastLeft && right == mLastRight && triggerLeft == mLastTriggerLeft && triggerRight == mLastTriggerRight) return;
      mBackend.SetTriggerPads(left / 65535.0, right / 65535.0, triggerLeft / 65535.0, triggerRight / 65535.0);
      mLastLeft         = left;
      mLastRight        = right;
      mLastTriggerLeft  = triggerLeft;
      mLastTriggerRight = triggerRight;
      return;
    }
    mLastTriggerLeft = mLastTriggerRight = 0;  // XInput can't drive the triggers

    if (pad < 0 || pad >= RUMBLE_MAX_PADS) pad = 0;
    if (pad != mPad) {
      mBackend.SetMotors(mPad, 0, 0);
      mPad      = pad;
      mLastLeft = mLastRight = -1;
    }

    if (left == mLastLeft && right == mLastRight) return;
    if (mBackend.SetMotors(mPad, left, right)) {
      mLastLeft  = left;
      mLastRight = right;
    } else {
      // not connected: resend once it comes back
      mLastLeft = mLastRight = -1;
    }
  }

  RumbleBackend& mBackend;
  RumbleEffects  mEffects;
  int            mPad;
  int            mLastLeft;  // last sent values, -1 = resend
  int            mLastRight;
  int            mLastTriggerLeft;
  int            mLastTriggerRight;
  bool           mOnTriggers;  // last output went through the trigger backend (else XInput)
  bool           mStopped;
  double         mLastTick;
  unsigned int   mStopGeneration;
};
