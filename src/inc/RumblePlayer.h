/*
// clang-format off
//
//    MIT License
//    Rumble: Copyright (c) 2026 Martin Penkava
//
// clang-format on
*/

// One UG2 player's rumble, the path game -> car snapshot -> detected events -> rumble core -> pad, and pad
// selection. Pure: the backend is the only way out, so the host tests drive it with a fake. The ASI owns one
// RumblePlayer over RumbleWinBackend, feeds it every sampled tick and calls Watchdog from its own thread.
//
// Stop cases, and where each is handled:
// - paused, menus / garage / FE preview, replay, the pre-race intro: the sample's game state; the core plays silence for
//   any state but Driving and Countdown, and the detectors forget the previous tick. Where the world isn't stepped (offline pause,
//   front end) there is no tick at all and the watchdog stops the motors.
// - the AI drives the player's car (driver type 2): Tick plays the tick as Autopilot (RumbleClassifyDriver).
// - focus lost: Tick plays the tick as Paused; Watchdog stops the motors between ticks.
// - ticks stop, or the car read faults: no tick reaches the device and the watchdog stops it after
//   RUMBLE_WATCHDOG_TIMEOUT.
// - DLL detach: the ASI calls RumbleStopAllPads (fromDllMain); Stop is the same for one player.

#pragma once

#include "RumbleConfig.h"
#include "RumbleCore.h"
#include "RumbleDetectors.h"
#include "RumbleGame.h"

class RumblePlayer {
 public:
  explicit RumblePlayer(RumbleBackend& backend) : device_(backend) {
    device_.Effects().SetSurfaceTable(RumbleUG2SurfaceWaves, kSurfaceClassCount);  // ticket 07
  }

  // One sampled tick to pad (0-3). focused: the game window is the foreground window. Returns the tick's detected
  // events, for the telemetry log.
  RumbleEvents Tick(const RumbleUG2Sample& sample, bool focused, const RumbleSettings& settings, int pad) {
    RumbleEvents none = {};
    if (!sample.carRead) {
      RumbleResetDetectors(detectors_);
      return none;
    }
    RumbleDetectorInput in = {};
    in.time                = sample.time;
    in.car                 = sample.car;
    in.collisions          = sample.collisions;
    RumbleGameState state  = focused ? RumbleClassifyDriver(sample.state, sample.car) : kRumblePaused;
    in.snapshot            = RumbleMakeCarSnapshot(state, sample.car);
    RumbleEvents events    = RumbleDetectEvents(detectors_, in);
    device_.Tick(in.snapshot, events, sample.time, settings, pad);
    return events;
  }

  // call often from a thread that keeps running when the game stops ticking
  void Watchdog(double now, bool focused, const RumbleSettings& settings) { device_.Watchdog(now, focused, settings); }

  RumbleLevels Sent() const { return device_.Sent(); }
  bool         SentToTriggers() const { return device_.SentToTriggers(); }

  void Stop(double now, const RumbleSettings& settings) {
    RumbleResetDetectors(detectors_);
    device_.Stop(now, settings);
  }

 private:
  RumbleDevice        device_;
  RumbleDetectorState detectors_;
};

// one XInput slot as polled: connected, and XINPUT_STATE::dwPacketNumber, which changes whenever the input does
struct RumblePadReading {
  bool     connected;
  unsigned packet;
};

// Which pad the [Rumble] Pad setting means right now. A fixed setting is that pad; RUMBLE_PAD_LAST_ACTIVE is the pad
// whose input changed last, starting on (and falling back to) the first connected pad, and pad 0 before any is seen.
class RumblePadPicker {
 public:
  void Update(const RumblePadReading pads[RUMBLE_MAX_PADS]) {
    for (int i = 0; i < RUMBLE_MAX_PADS; i++) {
      if (pads[i].connected && seen_[i] && pads[i].packet != packet_[i]) active_ = i;
      seen_[i]   = pads[i].connected;
      packet_[i] = pads[i].packet;
    }
    if (active_ >= 0 && seen_[active_]) return;
    active_ = -1;
    for (int i = 0; i < RUMBLE_MAX_PADS && active_ < 0; i++)
      if (seen_[i]) active_ = i;
  }

  int Pad(int setting) const {
    if (setting >= 0 && setting < RUMBLE_MAX_PADS) return setting;
    return active_ >= 0 ? active_ : 0;
  }

 private:
  bool     seen_[RUMBLE_MAX_PADS]   = {};  // connected at the last Update
  unsigned packet_[RUMBLE_MAX_PADS] = {};
  int      active_                  = -1;
};
