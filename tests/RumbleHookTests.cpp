// Host-side tests for the ASI's pure decisions: is the tick prologue the one we expect, and what bytes do the
// patch and the trampoline get. No game memory: the tests feed byte buffers and addresses.
#include "doctest.h"

#include "RumbleHook.h"

namespace {

// speed2.exe v1.2 US at 0x406460, docs/research/pc-tick-hook.md section 2.1
const unsigned char kStockTick[] = {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF0, 0x83, 0xEC, 0x24, 0x53, 0x56, 0x57};

}  // namespace

TEST_CASE("the stock v1.2 tick prologue matches") {
  CHECK(RumbleCheckTickPrologue(kStockTick, sizeof(kStockTick)) == kPrologueMatch);
}

TEST_CASE("a jump at the tick means another mod hooked it first") {
  const unsigned char relJmp[]  = {0xE9, 0x10, 0x20, 0x30, 0x40, 0xF0, 0x83, 0xEC, 0x24};
  const unsigned char absJmp[]  = {0xFF, 0x25, 0x10, 0x20, 0x30, 0x40, 0x83, 0xEC, 0x24};
  const unsigned char pushRet[] = {0x68, 0x10, 0x20, 0x30, 0x40, 0xC3, 0x83, 0xEC, 0x24};
  CHECK(RumbleCheckTickPrologue(relJmp, sizeof(relJmp)) == kPrologueHooked);
  CHECK(RumbleCheckTickPrologue(absJmp, sizeof(absJmp)) == kPrologueHooked);
  CHECK(RumbleCheckTickPrologue(pushRet, sizeof(pushRet)) == kPrologueHooked);
}

TEST_CASE("any other bytes are unknown code") {
  // the right function start with a different frame size, as another build might have
  const unsigned char otherBuild[] = {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF0, 0x83, 0xEC, 0x28};
  const unsigned char zeros[9]     = {};
  CHECK(RumbleCheckTickPrologue(otherBuild, sizeof(otherBuild)) == kPrologueUnknown);
  CHECK(RumbleCheckTickPrologue(zeros, sizeof(zeros)) == kPrologueUnknown);
}

TEST_CASE("fewer bytes than the check needs are unreadable, never a match") {
  CHECK(RumbleCheckTickPrologue(kStockTick, 8) == kPrologueUnreadable);
  CHECK(RumbleCheckTickPrologue(kStockTick, 0) == kPrologueUnreadable);
  CHECK(RumbleCheckTickPrologue(NULL, 9) == kPrologueUnreadable);
}

TEST_CASE("the log line says why the hook was skipped and what was found") {
  const unsigned char relJmp[] = {0xE9, 0x10, 0x20, 0x30, 0x40, 0xF0, 0x83, 0xEC, 0x24};
  CHECK(RumbleDescribeTickPrologue(relJmp, sizeof(relJmp)) ==
        "not hooked: 0x406460 is already patched by another mod "
        "(found E9 10 20 30 40 F0 83 EC 24, expected 55 8B EC 83 E4 F0 83 EC 24)");

  const unsigned char zeros[9] = {};
  CHECK(RumbleDescribeTickPrologue(zeros, sizeof(zeros)) ==
        "not hooked: unknown code at 0x406460, not speed2.exe v1.2 US? "
        "(found 00 00 00 00 00 00 00 00 00, expected 55 8B EC 83 E4 F0 83 EC 24)");

  CHECK(RumbleDescribeTickPrologue(NULL, 0) == "not hooked: 0x406460 is not readable, not speed2.exe v1.2 US?");
}

TEST_CASE("the patch jumps from the tick to the detour and pads the cut instruction") {
  unsigned char patch[RUMBLE_TICK_STOLEN_BYTES];
  RumbleBuildTickPatch(0x10001000, patch);
  // 0x10001000 - (0x406460 + 5) = 0x0FBFAB9B; the sixth byte is the tail of `and esp,-16`
  const unsigned char expected[] = {0xE9, 0x9B, 0xAB, 0xBF, 0x0F, 0x90};
  CHECK(RumbleHexBytes(patch, sizeof(patch)) == RumbleHexBytes(expected, sizeof(expected)));
}

TEST_CASE("the trampoline replays the whole stolen prologue and resumes after it") {
  unsigned char tramp[RUMBLE_TICK_TRAMPOLINE_BYTES];
  RumbleBuildTickTrampoline(0x10000000, tramp);
  // push ebp / mov ebp,esp / and esp,-16, then jmp 0x406466: 0x406466 - (0x10000006 + 5) = 0xF040645B
  const unsigned char expected[] = {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF0, 0xE9, 0x5B, 0x64, 0x40, 0xF0};
  CHECK(sizeof(tramp) == sizeof(expected));
  CHECK(RumbleHexBytes(tramp, sizeof(tramp)) == RumbleHexBytes(expected, sizeof(expected)));
}

TEST_CASE("the log line for the stock code says it will hook") {
  CHECK(RumbleDescribeTickPrologue(kStockTick, sizeof(kStockTick)) == "0x406460 matches speed2.exe v1.2 US");
}
