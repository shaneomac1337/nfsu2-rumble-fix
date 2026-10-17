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
