/*
// clang-format off
//
//    MIT License
//    Rumble: Copyright (c) 2026 Martin Penkava
//
// clang-format on
*/

// The pure half of the ASI's prologue hooks: deciding whether the code at a hook site is the code we expect, and
// building the bytes of the patch and the trampoline. One RumblePrologueHook describes a site; the tick hook
// (below) and the collision hook (RumbleCollisions.h) are two of them. No Windows headers and no game memory, so the
// host tests drive it. The ASI half that writes the bytes is PrologueHook.cpp.
//
// Addresses and names: troikoss/nfsu2-re @ 1087484 (MIT), https://github.com/troikoss/nfsu2-re
// (HumanSteeringFeedback.cpp). Prologue, stolen length and callers: docs/research/pc-tick-hook.md.

#pragma once

#include <stddef.h>
#include <stdint.h>

#include <string>

enum RumblePrologueCheck {
  kPrologueMatch,       // the stock v1.2 code: safe to hook
  kPrologueHooked,      // starts with a jump: another mod got there first
  kPrologueUnknown,     // other code: a different exe or version
  kPrologueUnreadable,  // fewer bytes than the check needs (the page isn't there)
};

const size_t RUMBLE_JMP_BYTES      = 5;   // E9 rel32
const size_t RUMBLE_HOOK_MAX_BYTES = 16;  // the longest prologue check or patch a hook site may have

// A hook site. The patch overwrites the first stolenBytes of the prologue (whole instructions, none IP-relative,
// nothing jumps into them) with a jmp to the detour, padded with nops. The trampoline replays those bytes and jumps
// back to addr + stolenBytes. checkBytes of the stock prologue are compared before anything is written.
struct RumblePrologueHook {
  uint32_t             addr;
  const unsigned char* prologue;     // the stock bytes at addr
  size_t               checkBytes;   // how many of them must match; <= RUMBLE_HOOK_MAX_BYTES
  size_t               stolenBytes;  // RUMBLE_JMP_BYTES .. checkBytes
};

inline size_t RumbleTrampolineBytes(const RumblePrologueHook& hook) { return hook.stolenBytes + RUMBLE_JMP_BYTES; }

// bytes: what is at hook.addr now; count: how many of them could be read
inline RumblePrologueCheck RumbleCheckPrologue(const RumblePrologueHook& hook, const unsigned char* bytes, size_t count) {
  if (!bytes || count < hook.checkBytes) return kPrologueUnreadable;

  bool match = true;
  for (size_t i = 0; i < hook.checkBytes; i++) match = match && bytes[i] == hook.prologue[i];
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

// " (found <bytes>, expected <bytes>)" for a log line about a site that didn't match
inline std::string RumbleDescribeMismatch(const RumblePrologueHook& hook, const unsigned char* bytes) {
  return " (found " + RumbleHexBytes(bytes, hook.checkBytes) + ", expected " +
         RumbleHexBytes(hook.prologue, hook.checkBytes) + ")";
}

// E9 rel32 at `from` that lands on `to`
inline void RumbleWriteJmp(unsigned char* out, uint32_t from, uint32_t to) {
  uint32_t rel = to - (from + RUMBLE_JMP_BYTES);
  out[0]       = 0xE9;
  for (int i = 0; i < 4; i++) out[1 + i] = (unsigned char)(rel >> (8 * i));
}

// the hook.stolenBytes bytes that go at hook.addr
inline void RumbleBuildPatch(const RumblePrologueHook& hook, uint32_t detourAddr, unsigned char* out) {
  RumbleWriteJmp(out, hook.addr, detourAddr);
  for (size_t i = RUMBLE_JMP_BYTES; i < hook.stolenBytes; i++) out[i] = 0x90;
}

// the RumbleTrampolineBytes(hook) bytes of the trampoline that will live at trampolineAddr; calling it runs the
// original function
inline void RumbleBuildTrampoline(const RumblePrologueHook& hook, uint32_t trampolineAddr, unsigned char* out) {
  for (size_t i = 0; i < hook.stolenBytes; i++) out[i] = hook.prologue[i];
  RumbleWriteJmp(out + hook.stolenBytes, trampolineAddr + (uint32_t)hook.stolenBytes, hook.addr + (uint32_t)hook.stolenBytes);
}

// --- the tick: HumanSteering::UpdateForceFeedback(float input, int device), __thiscall, RET 8 (troikoss/nfsu2-re) ---
//
// The patch takes the first three instructions (push ebp / mov ebp,esp / and esp,-16; 6 bytes) and the trampoline
// resumes at 0x406466 (sub esp,0x24). The original addresses its arguments through ebp and leaves through
// mov esp,ebp / pop ebp / ret 8, so the stack realignment works the same from the trampoline.

// push ebp / mov ebp,esp / and esp,-16 / sub esp,0x24 (speed2.exe v1.2 US)
const unsigned char      kRumbleTickPrologue[] = {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF0, 0x83, 0xEC, 0x24};
const RumblePrologueHook kRumbleTickHook       = {0x406460, kRumbleTickPrologue, sizeof(kRumbleTickPrologue), 6};

// the one log line the hook writes about what it found at 0x406460
inline std::string RumbleDescribeTickPrologue(const unsigned char* bytes, size_t count) {
  RumblePrologueCheck check = RumbleCheckPrologue(kRumbleTickHook, bytes, count);
  if (check == kPrologueMatch) return "0x406460 matches speed2.exe v1.2 US";
  if (check == kPrologueUnreadable) return "not hooked: 0x406460 is not readable, not speed2.exe v1.2 US?";

  std::string found = RumbleDescribeMismatch(kRumbleTickHook, bytes);
  if (check == kPrologueHooked) return "not hooked: 0x406460 is already patched by another mod" + found;
  return "not hooked: unknown code at 0x406460, not speed2.exe v1.2 US?" + found;
}
