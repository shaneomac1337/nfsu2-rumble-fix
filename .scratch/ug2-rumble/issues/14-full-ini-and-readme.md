# 14: Full ini and README

**What to build:** A player can install and tune the mod from the shipped ini and README alone, with the same keys and defaults as the MW mod.

**Blocked by:** 07, 08, 09, 10, 11, 12.

**Status:** ready-for-agent

- [ ] The shipped ini has every `[Rumble]` key from MW plus the pad key, with the MW defaults and a comment on each
- [ ] The game's Feedback option has no effect (ADR 0001), and the README says the ini is the only switch
- [ ] A host test checks that the shipped defaults match the MW values
- [ ] The README covers installing next to XtendedInput 2.7 and Widescreen Fix, every setting, the supported exe and the telemetry log, and credits troikoss/nfsu2-re (MIT) for the UG2 addresses
- [ ] Effects left out for lack of a reliable signal are listed
