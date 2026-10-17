/*
// clang-format off
//
//    MIT License
//    Rumble: Copyright (c) 2026 Martin Penkava
//
// clang-format on
*/

// The pure half of the tick hook: deciding whether the code at the hook site is the code we expect, and building
// the bytes of the patch and the trampoline. No Windows headers and no game memory, so the host tests drive it.
//
// Addresses and names: troikoss/nfsu2-re @ 1087484 (MIT), https://github.com/troikoss/nfsu2-re
// (HumanSteeringFeedback.cpp). Prologue, stolen length and callers: docs/research/pc-tick-hook.md.

#pragma once

#include <stddef.h>
#include <stdint.h>

#include <string>

// HumanSteering::UpdateForceFeedback(float input, int device), __thiscall, RET 8 (troikoss/nfsu2-re)
const uint32_t RUMBLE_TICK_ADDR = 0x406460;

// push ebp / mov ebp,esp / and esp,-16 / sub esp,0x24 (speed2.exe v1.2 US)
const unsigned char kRumbleTickPrologue[]   = {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF0, 0x83, 0xEC, 0x24};
const size_t        RUMBLE_TICK_CHECK_BYTES = sizeof(kRumbleTickPrologue);

enum RumblePrologueCheck {
  kPrologueMatch,       // the stock v1.2 code: safe to hook
  kPrologueHooked,      // starts with a jump: another mod got there first
  kPrologueUnknown,     // other code: a different exe or version
  kPrologueUnreadable,  // fewer bytes than the check needs (the page isn't there)
};

// bytes: what is at RUMBLE_TICK_ADDR now; count: how many of them could be read
inline RumblePrologueCheck RumbleCheckTickPrologue(const unsigned char* bytes, size_t count) {
  if (!bytes || count < RUMBLE_TICK_CHECK_BYTES) return kPrologueUnreadable;

  bool match = true;
  for (size_t i = 0; i < RUMBLE_TICK_CHECK_BYTES; i++) match = match && bytes[i] == kRumbleTickPrologue[i];
  if (match) return kPrologueMatch;

  // the usual detour starts: jmp rel32, jmp rel8, jmp [abs32], push imm32 + ret
  if (bytes[0] == 0xE9 || bytes[0] == 0xEB) return kPrologueHooked;
  if (bytes[0] == 0xFF && bytes[1] == 0x25) return kPrologueHooked;
  if (bytes[0] == 0x68 && bytes[5] == 0xC3) return kPrologueHooked;
  return kPrologueUnknown;
}

inline std::string RumbleHexBytes(const unsigned char* bytes, size_t count) {
  static const char digits[] = "0123456789ABCDEF";
  std::string       out;
  for (size_t i = 0; i < count; i++) {
    if (i) out += ' ';
    out += digits[bytes[i] >> 4];
    out += digits[bytes[i] & 15];
  }
  return out;
}

// the one log line the hook writes about what it found at RUMBLE_TICK_ADDR
inline std::string RumbleDescribeTickPrologue(const unsigned char* bytes, size_t count) {
  RumblePrologueCheck check = RumbleCheckTickPrologue(bytes, count);
  if (check == kPrologueMatch) return "0x406460 matches speed2.exe v1.2 US";
  if (check == kPrologueUnreadable) return "not hooked: 0x406460 is not readable, not speed2.exe v1.2 US?";

  std::string found = " (found " + RumbleHexBytes(bytes, RUMBLE_TICK_CHECK_BYTES) + ", expected " +
                      RumbleHexBytes(kRumbleTickPrologue, RUMBLE_TICK_CHECK_BYTES) + ")";
  if (check == kPrologueHooked) return "not hooked: 0x406460 is already patched by another mod" + found;
  return "not hooked: unknown code at 0x406460, not speed2.exe v1.2 US?" + found;
}

// --- the detour ---
//
// The patch overwrites the first three instructions (push ebp / mov ebp,esp / and esp,-16; 6 bytes, none
// IP-relative, nothing jumps into them) with a jmp to the detour plus one nop. The trampoline replays those three
// instructions and jumps back to 0x406466 (sub esp,0x24). The original addresses its arguments through ebp and
// leaves through mov esp,ebp / pop ebp / ret 8, so the stack realignment works the same from the trampoline.

const size_t   RUMBLE_TICK_STOLEN_BYTES     = 6;
const uint32_t RUMBLE_TICK_RESUME_ADDR      = RUMBLE_TICK_ADDR + RUMBLE_TICK_STOLEN_BYTES;
const size_t   RUMBLE_TICK_TRAMPOLINE_BYTES = RUMBLE_TICK_STOLEN_BYTES + 5;

// E9 rel32 at `from` that lands on `to`
inline void RumbleWriteJmp(unsigned char* out, uint32_t from, uint32_t to) {
  uint32_t rel = to - (from + 5);
  out[0]       = 0xE9;
  for (int i = 0; i < 4; i++) out[1 + i] = (unsigned char)(rel >> (8 * i));
}

// the bytes that go at RUMBLE_TICK_ADDR
inline void RumbleBuildTickPatch(uint32_t detourAddr, unsigned char out[RUMBLE_TICK_STOLEN_BYTES]) {
  RumbleWriteJmp(out, RUMBLE_TICK_ADDR, detourAddr);
  for (size_t i = 5; i < RUMBLE_TICK_STOLEN_BYTES; i++) out[i] = 0x90;
}

// the bytes of the trampoline that will live at trampolineAddr; calling it runs the original tick
inline void RumbleBuildTickTrampoline(uint32_t trampolineAddr, unsigned char out[RUMBLE_TICK_TRAMPOLINE_BYTES]) {
  for (size_t i = 0; i < RUMBLE_TICK_STOLEN_BYTES; i++) out[i] = kRumbleTickPrologue[i];
  RumbleWriteJmp(out + RUMBLE_TICK_STOLEN_BYTES, trampolineAddr + RUMBLE_TICK_STOLEN_BYTES, RUMBLE_TICK_RESUME_ADDR);
}
