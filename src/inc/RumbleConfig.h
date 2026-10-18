/*
// clang-format off
//
//    MIT License
//    Rumble: Copyright (c) 2026 Martin Penkava
//
// clang-format on
*/

// NFSU2_Rumble.ini -> RumbleSettings. The [Rumble] keys follow the MW fork's InitConfig
// (shaneomac1337/NFS-XtendedInput @ b5aa64c, src/Main.hpp). A key that is missing or not a number keeps the default.
// UG2 addresses (0x406460, 0x5a9620, 0x5eb420): troikoss/nfsu2-re @ 1087484 (MIT), https://github.com/troikoss/nfsu2-re

#pragma once

#include <stdlib.h>

#include <mINI/src/mini/ini.h>

#include "RumbleCore.h"

const char* const RUMBLE_INI_NAME = "NFSU2_Rumble.ini";

// a whole number at the start of text, like MW's std::stol, but false instead of throwing when there is none
inline bool RumbleParseLong(const std::string& text, long& out) {
  const char* begin = text.c_str();
  char*       end   = NULL;
  long        value = strtol(begin, &end, 10);
  if (end == begin) return false;
  out = value;
  return true;
}

inline void RumbleReadBool(const mINI::INIMap<std::string>& section, const char* key, bool& value) {
  long number;
  if (section.has(key) && RumbleParseLong(section.get(key), number)) value = number != 0;
}

// a number at the start of text, like MW's std::stof, but false instead of throwing when there is none
inline bool RumbleParseFloat(const std::string& text, float& out) {
  const char* begin = text.c_str();
  char*       end   = NULL;
  double      value = strtod(begin, &end);
  if (end == begin) return false;
  out = (float)value;
  return true;
}

// a whole number clamped to [lo, hi], like MW's (int)clampf((float)std::stol(...), lo, hi)
inline void RumbleReadInt(const mINI::INIMap<std::string>& section, const char* key, int lo, int hi, int& value) {
  long number;
  if (!section.has(key) || !RumbleParseLong(section.get(key), number)) return;
  value = number < lo ? lo : (number > hi ? hi : (int)number);
}

// a number clamped to [lo, hi], like MW's clampf(std::stof(...), lo, hi)
inline void RumbleReadFloat(const mINI::INIMap<std::string>& section, const char* key, float lo, float hi, float& value) {
  float number;
  if (!section.has(key) || !RumbleParseFloat(section.get(key), number)) return;
  value = number < lo ? lo : (number > hi ? hi : number);
}

inline RumbleSettings RumbleReadSettings(const mINI::INIStructure& ini) {
  RumbleSettings settings;
  if (!ini.has("Rumble")) return settings;
  const mINI::INIMap<std::string>& rumble = ini.get("Rumble");
  RumbleReadBool(rumble, "Enabled", settings.enabled);
  RumbleReadFloat(rumble, "Intensity", 0.0f, 2.0f, settings.intensity);
  RumbleReadFloat(rumble, "LeftMotorScale", 0.0f, 2.0f, settings.leftMotorScale);
  RumbleReadFloat(rumble, "RightMotorScale", 0.0f, 2.0f, settings.rightMotorScale);
  RumbleReadBool(rumble, "SwapMotors", settings.swapMotors);
  const char* categoryKeys[kRumbleCategoryCount] = {"Impacts", "Surface", "Tyres", "Car"};  // RumbleCategory order
  for (int i = 0; i < kRumbleCategoryCount; i++)
    RumbleReadFloat(rumble, categoryKeys[i], 0.0f, 2.0f, settings.category[i]);
  RumbleReadInt(rumble, "GearShift", kShiftOff, kShiftPresetCount - 1, settings.gearShift);
  RumbleReadBool(rumble, "Telemetry", settings.telemetry);
  // There is no key for the game's pause-menu Feedback option, and nothing reads it (ADR 0001): the tick detour runs
  // before 0x406460's own checks and the collision detour before 0x5a9620's Feedback test (0x5eb420).
  // trigger rumble (ticket 11)
  RumbleReadInt(rumble, "ImpulseTriggers", kTriggersOff, kTriggerModeCount - 1, settings.impulseTriggers);
  RumbleReadFloat(rumble, "TriggerIntensity", 0.0f, 2.0f, settings.triggerIntensity);
  RumbleReadBool(rumble, "TriggerPedalScaling", settings.triggerPedalScaling);
  return settings;
}

// [Rumble] Pad: the XInput pad the rumble goes to. 0-3 is that pad; RUMBLE_PAD_LAST_ACTIVE (-1) follows the pad that
// was used last. Not in the MW fork, whose rumble went through the game's own pad; the default 0 is the pad
// XtendedInput 2.7 reads. Anything else keeps pad 0.
const int RUMBLE_PAD_LAST_ACTIVE = -1;

inline int RumbleReadPad(const mINI::INIStructure& ini) {
  long pad;
  if (!ini.has("Rumble")) return 0;
  const mINI::INIMap<std::string>& rumble = ini.get("Rumble");
  if (!rumble.has("Pad") || !RumbleParseLong(rumble.get("Pad"), pad)) return 0;
  return pad >= RUMBLE_PAD_LAST_ACTIVE && pad <= 3 ? (int)pad : 0;
}

// a missing or unreadable file gives the defaults; pad, if given, gets the Pad key
inline RumbleSettings RumbleLoadSettings(const std::string& path, int* pad = NULL) {
  mINI::INIFile      file(path);
  mINI::INIStructure ini;
  file.read(ini);
  if (pad) *pad = RumbleReadPad(ini);
  return RumbleReadSettings(ini);
}

// modulePath with its file name replaced by fileName
inline std::string RumbleFileNextTo(const std::string& modulePath, const char* fileName) {
  size_t slash = modulePath.find_last_of("\\/");
  if (slash == std::string::npos) return fileName;
  return modulePath.substr(0, slash + 1) + fileName;
}

// the ASI's path with its extension replaced by .log
inline std::string RumbleLogPathFor(const std::string& modulePath) {
  size_t slash = modulePath.find_last_of("\\/");
  size_t dot   = modulePath.find_last_of('.');
  if (dot == std::string::npos || (slash != std::string::npos && dot < slash)) return modulePath + ".log";
  return modulePath.substr(0, dot) + ".log";
}

// the ASI's path with its extension replaced by _telemetry.csv (Telemetry = 1)
inline std::string RumbleTelemetryPathFor(const std::string& modulePath) {
  std::string log = RumbleLogPathFor(modulePath);
  return log.substr(0, log.size() - 4) + "_telemetry.csv";
}

// the same with the game start's time stamp (YYYYMMDD-HHMMSS), one file per start so a restart keeps the last drive
inline std::string RumbleTelemetryPathFor(const std::string& modulePath, const std::string& stamp) {
  std::string path = RumbleTelemetryPathFor(modulePath);
  return path.substr(0, path.size() - 4) + "_" + stamp + ".csv";
}
