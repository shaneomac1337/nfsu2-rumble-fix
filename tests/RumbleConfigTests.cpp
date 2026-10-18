// Host-side tests for reading NFSU2_Rumble.ini into the core's settings.
#include "doctest.h"

#include <stdio.h>

#include <fstream>

#include "RumbleConfig.h"

TEST_CASE("Enabled = 0 turns the mod off") {
  mINI::INIStructure ini;
  ini["Rumble"]["Enabled"] = "0";
  CHECK(RumbleReadSettings(ini).enabled == false);
}

TEST_CASE("Telemetry = 1 turns the logger on") {
  mINI::INIStructure ini;
  ini["Rumble"]["Telemetry"] = "1";
  RumbleSettings s           = RumbleReadSettings(ini);
  CHECK(s.telemetry == true);
  CHECK(s.enabled == true);
}

TEST_CASE("missing section, missing keys and non-numbers keep the defaults") {
  mINI::INIStructure none;
  CHECK(RumbleReadSettings(none).enabled == true);
  CHECK(RumbleReadSettings(none).telemetry == false);

  mINI::INIStructure junk;
  junk["Rumble"]["Enabled"]   = "off";
  junk["Rumble"]["Telemetry"] = "";
  CHECK(RumbleReadSettings(junk).enabled == true);
  CHECK(RumbleReadSettings(junk).telemetry == false);
}

TEST_CASE("the ini file is read case-insensitively with spaces around =") {
  const char* path = "RumbleConfigTests.ini";
  {
    std::ofstream f(path);
    f << "; test\n[rumble]\nENABLED = 0\ntelemetry=1\n";
  }
  RumbleSettings s = RumbleLoadSettings(path);
  CHECK(s.enabled == false);
  CHECK(s.telemetry == true);
  remove(path);
}

TEST_CASE("no ini file gives the defaults") {
  RumbleSettings s = RumbleLoadSettings("no such dir\\NFSU2_Rumble.ini");
  CHECK(s.enabled == true);
  CHECK(s.telemetry == false);
}

TEST_CASE("the ini and log sit next to the ASI") {
  CHECK(RumbleFileNextTo("D:\\Games\\NFSU2\\scripts\\NFSU2_Rumble.asi", "NFSU2_Rumble.ini") ==
        "D:\\Games\\NFSU2\\scripts\\NFSU2_Rumble.ini");
  CHECK(RumbleFileNextTo("NFSU2_Rumble.asi", "NFSU2_Rumble.log") == "NFSU2_Rumble.log");
}

TEST_CASE("the log is named after the ASI, so a renamed second copy keeps its own log") {
  CHECK(RumbleLogPathFor("D:\\NFSU2\\scripts\\NFSU2_Rumble.asi") == "D:\\NFSU2\\scripts\\NFSU2_Rumble.log");
  CHECK(RumbleLogPathFor("D:\\NFSU2\\scripts\\Rumble2.asi") == "D:\\NFSU2\\scripts\\Rumble2.log");
  CHECK(RumbleLogPathFor("D:\\v1.2\\scripts\\NFSU2_Rumble") == "D:\\v1.2\\scripts\\NFSU2_Rumble.log");
}

TEST_CASE("the telemetry log sits next to the ASI log, named after the ASI") {
  CHECK(RumbleTelemetryPathFor("D:\\NFSU2\\scripts\\NFSU2_Rumble.asi") ==
        "D:\\NFSU2\\scripts\\NFSU2_Rumble_telemetry.csv");
  CHECK(RumbleTelemetryPathFor("D:\\v1.2\\scripts\\NFSU2_Rumble") == "D:\\v1.2\\scripts\\NFSU2_Rumble_telemetry.csv");
}

TEST_CASE("each game start gets its own telemetry file, stamped with the start time, so a restart keeps the last drive") {
  CHECK(RumbleTelemetryPathFor("D:\\NFSU2\\scripts\\NFSU2_Rumble.asi", "20261017-205012") ==
        "D:\\NFSU2\\scripts\\NFSU2_Rumble_telemetry_20261017-205012.csv");
}

TEST_CASE("Pad picks pad 0-3 or -1 for the last active pad, and defaults to pad 0") {
  CHECK(RumbleReadPad(mINI::INIStructure()) == 0);
  const char* values[] = {"0", "1", "2", "3", "-1"};
  int         pads[]   = {0, 1, 2, 3, RUMBLE_PAD_LAST_ACTIVE};
  for (int i = 0; i < 5; i++) {
    mINI::INIStructure ini;
    ini["Rumble"]["Pad"] = values[i];
    CHECK(RumbleReadPad(ini) == pads[i]);
  }
}

TEST_CASE("a Pad value out of range or not a number keeps pad 0") {
  const char* junk[] = {"4", "-2", "99", "last", ""};
  for (const char* value : junk) {
    mINI::INIStructure ini;
    ini["Rumble"]["Pad"] = value;
    CHECK(RumbleReadPad(ini) == 0);
  }
}

TEST_CASE("the Pad key is read from the ini file") {
  const char* path = "RumbleConfigTests_pad.ini";
  {
    std::ofstream f(path);
    f << "[Rumble]\nPad = 3\n";
  }
  int pad = 0;
  RumbleLoadSettings(path, &pad);
  remove(path);
  CHECK(pad == 3);
}

// --- trigger rumble keys (ticket 11), read and clamped like the MW fork's InitConfig ---

TEST_CASE("ImpulseTriggers picks off, always or auto, and out-of-range values clamp like MW") {
  CHECK(RumbleReadSettings(mINI::INIStructure()).impulseTriggers == kTriggersAuto);
  const char* values[] = {"0", "1", "2", "-3", "7"};
  int         modes[]  = {kTriggersOff, kTriggersOn, kTriggersAuto, kTriggersOff, kTriggersAuto};
  for (int i = 0; i < 5; i++) {
    mINI::INIStructure ini;
    ini["Rumble"]["ImpulseTriggers"] = values[i];
    CHECK(RumbleReadSettings(ini).impulseTriggers == modes[i]);
  }
  mINI::INIStructure junk;
  junk["Rumble"]["ImpulseTriggers"] = "on";
  CHECK(RumbleReadSettings(junk).impulseTriggers == kTriggersAuto);
}

TEST_CASE("TriggerIntensity reads a number from 0 to 2") {
  CHECK(RumbleReadSettings(mINI::INIStructure()).triggerIntensity == 1.0f);
  const char* values[] = {"0.5", "0", "1.75", "3", "-1", "loud"};
  float       wanted[] = {0.5f, 0.0f, 1.75f, 2.0f, 0.0f, 1.0f};
  for (int i = 0; i < 6; i++) {
    mINI::INIStructure ini;
    ini["Rumble"]["TriggerIntensity"] = values[i];
    CHECK(RumbleReadSettings(ini).triggerIntensity == doctest::Approx(wanted[i]));
  }
}

TEST_CASE("TriggerPedalScaling = 0 turns pedal scaling off") {
  CHECK(RumbleReadSettings(mINI::INIStructure()).triggerPedalScaling == true);
  mINI::INIStructure ini;
  ini["Rumble"]["TriggerPedalScaling"] = "0";
  CHECK(RumbleReadSettings(ini).triggerPedalScaling == false);
  ini["Rumble"]["TriggerPedalScaling"] = "1";
  CHECK(RumbleReadSettings(ini).triggerPedalScaling == true);
}

// --- the rest of the MW [Rumble] keys (ticket 14) ---

TEST_CASE("Intensity and the motor scales read a number from 0 to 2") {
  const char* values[] = {"0.5", "1.75", "3", "-1", "strong"};
  float       wanted[] = {0.5f, 1.75f, 2.0f, 0.0f, 1.0f};
  for (int i = 0; i < 5; i++) {
    CAPTURE(values[i]);
    mINI::INIStructure intensity, left, right;
    intensity["Rumble"]["Intensity"]   = values[i];
    left["Rumble"]["LeftMotorScale"]   = values[i];
    right["Rumble"]["RightMotorScale"] = values[i];
    CHECK(RumbleReadSettings(intensity).intensity == doctest::Approx(wanted[i]));
    CHECK(RumbleReadSettings(left).leftMotorScale == doctest::Approx(wanted[i]));
    CHECK(RumbleReadSettings(right).rightMotorScale == doctest::Approx(wanted[i]));
  }
}

TEST_CASE("SwapMotors = 1 swaps the motors") {
  CHECK(RumbleReadSettings(mINI::INIStructure()).swapMotors == false);
  mINI::INIStructure ini;
  ini["Rumble"]["SwapMotors"] = "1";
  CHECK(RumbleReadSettings(ini).swapMotors == true);
  ini["Rumble"]["SwapMotors"] = "0";
  CHECK(RumbleReadSettings(ini).swapMotors == false);
}

TEST_CASE("Impacts, Surface, Tyres and Car each set their own category's strength from 0 to 2") {
  const char* keys[]       = {"Impacts", "Surface", "Tyres", "Car"};
  int         categories[] = {kRumbleImpacts, kRumbleSurface, kRumbleTyres, kRumbleCar};
  for (int k = 0; k < 4; k++) {
    CAPTURE(keys[k]);
    mINI::INIStructure ini;
    ini["Rumble"][keys[k]] = "0.25";
    RumbleSettings s       = RumbleReadSettings(ini);
    for (int c = 0; c < 4; c++) CHECK(s.category[categories[c]] == doctest::Approx(c == k ? 0.25f : 1.0f));
    ini["Rumble"][keys[k]] = "5";
    CHECK(RumbleReadSettings(ini).category[categories[k]] == doctest::Approx(2.0f));
    ini["Rumble"][keys[k]] = "-5";
    CHECK(RumbleReadSettings(ini).category[categories[k]] == doctest::Approx(0.0f));
    ini["Rumble"][keys[k]] = "soft";
    CHECK(RumbleReadSettings(ini).category[categories[k]] == doctest::Approx(1.0f));
  }
}

TEST_CASE("GearShift picks off to max, and out-of-range values clamp like MW") {
  CHECK(RumbleReadSettings(mINI::INIStructure()).gearShift == kShiftMedium);
  const char* values[] = {"0", "1", "3", "4", "-1", "9", "max"};
  int         wanted[] = {kShiftOff, kShiftLow, kShiftStrong, kShiftMax, kShiftOff, kShiftMax, kShiftMedium};
  for (int i = 0; i < 7; i++) {
    CAPTURE(values[i]);
    mINI::INIStructure ini;
    ini["Rumble"]["GearShift"] = values[i];
    CHECK(RumbleReadSettings(ini).gearShift == wanted[i]);
  }
}

// --- the shipped data/NFSU2_Rumble.ini, parsed from the repo ---

static std::string ShippedIniPath() {
  std::string here = __FILE__;  // tests\RumbleConfigTests.cpp
  return here.substr(0, here.find_last_of("\\/") + 1) + "..\\data\\NFSU2_Rumble.ini";
}

TEST_CASE("the shipped ini has every MW [Rumble] key plus Pad, and nothing else") {
  mINI::INIFile      file(ShippedIniPath());
  mINI::INIStructure ini;
  REQUIRE(file.read(ini));
  REQUIRE(ini.has("Rumble"));
  // MW fork data/Config-MW/NFS_XtendedInput.ini [Rumble] @ b5aa64c, plus Pad
  const char* keys[] = {"Enabled",         "Intensity",        "LeftMotorScale",      "RightMotorScale", "SwapMotors",
                        "Impacts",         "Surface",          "Tyres",               "Car",             "GearShift",
                        "ImpulseTriggers", "TriggerIntensity", "TriggerPedalScaling", "Telemetry",       "Pad"};
  for (const char* key : keys) {
    CAPTURE(key);
    CHECK(ini.get("Rumble").has(key));
  }
  CHECK(ini.get("Rumble").size() == sizeof(keys) / sizeof(keys[0]));
  CHECK(ini.size() == 1);
}

TEST_CASE("the shipped ini's defaults are the MW values") {
  mINI::INIFile      file(ShippedIniPath());
  mINI::INIStructure ini;
  REQUIRE(file.read(ini));
  const mINI::INIMap<std::string>& rumble = ini.get("Rumble");
  // the MW values, as written in its shipped ini; numbers compared after parsing so "1.0" and "1.00" both pass
  const char* keys[]   = {"Enabled", "Intensity", "LeftMotorScale",  "RightMotorScale",  "SwapMotors",
                          "Impacts", "Surface",   "Tyres",           "Car",              "GearShift",
                          "ImpulseTriggers",      "TriggerIntensity", "TriggerPedalScaling", "Telemetry", "Pad"};
  float       wanted[] = {1, 1.0f, 1.0f, 1.0f, 0, 1.0f, 1.0f, 1.0f, 1.0f, 2, 2, 1.0f, 1, 0, 0};
  for (int i = 0; i < 15; i++) {
    CAPTURE(keys[i]);
    float value = -99.0f;
    CHECK(RumbleParseFloat(rumble.get(keys[i]), value));
    CHECK(value == wanted[i]);
  }

  // and the mod reads them as such
  RumbleSettings s = RumbleReadSettings(ini);
  CHECK(s.enabled == true);
  CHECK(s.intensity == 1.0f);
  CHECK(s.leftMotorScale == 1.0f);
  CHECK(s.rightMotorScale == 1.0f);
  CHECK(s.swapMotors == false);
  CHECK(s.category[kRumbleImpacts] == 1.0f);
  CHECK(s.category[kRumbleSurface] == 1.0f);
  CHECK(s.category[kRumbleTyres] == 1.0f);
  CHECK(s.category[kRumbleCar] == 1.0f);
  CHECK(s.gearShift == kShiftMedium);
  CHECK(s.impulseTriggers == kTriggersAuto);
  CHECK(s.triggerIntensity == 1.0f);
  CHECK(s.triggerPedalScaling == true);
  CHECK(s.telemetry == false);
  CHECK(RumbleReadPad(ini) == 0);
}

TEST_CASE("with no ini at all the mod uses the MW defaults too") {
  RumbleSettings s = RumbleLoadSettings("no such dir\\NFSU2_Rumble.ini");
  CHECK(s.intensity == 1.0f);
  CHECK(s.leftMotorScale == 1.0f);
  CHECK(s.rightMotorScale == 1.0f);
  CHECK(s.swapMotors == false);
  for (int c = 0; c < kRumbleCategoryCount; c++) CHECK(s.category[c] == 1.0f);
  CHECK(s.gearShift == kShiftMedium);
  CHECK(s.impulseTriggers == kTriggersAuto);
  CHECK(s.triggerIntensity == 1.0f);
  CHECK(s.triggerPedalScaling == true);
}
