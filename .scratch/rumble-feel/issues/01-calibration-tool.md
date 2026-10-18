# 01: Motor calibration tool

**What to build:** A standalone console program, built alongside the tests, that lets the player find where each of their pad's motors starts to spin. See the spec's "Calibration tool" decision.

**Blocked by:** None (can start immediately).

**Status:** ready-for-agent

- [ ] New console project in `src/NFSU2_Rumble.sln`, built with the solution (Win32, v143), linking only XInput: no game, no Windows.Gaming.Input, no ini
- [ ] Drives one XInput pad (the first connected one, or a slot given on the command line)
- [ ] Steps one motor at a time (heavy, then light) through low levels, e.g. 0-40 % in small steps, each held long enough to feel, with silence between steps, and prints each level as it plays
- [ ] Motors are always zeroed on exit, including Ctrl+C
- [ ] Short usage note in `docs/tooling.md` or the README's build section saying what it is and how to read the result (the floor constants in the core come from it)
- [ ] No automated tests (manual measuring tool, per spec)
