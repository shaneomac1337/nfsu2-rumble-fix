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
