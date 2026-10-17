# The ini is the only rumble switch

UG2's pause menu has a "Feedback:" option, but on PC it belongs to the DirectInput wheel force-feedback path, which XtendedInput 2.7 never lets find a device, so it is most likely hidden or inert for pad players. Honouring it would give an invisible, half-working switch. As in the MW fork's ADR 0002, `[Rumble] Enabled` in `NFSU2_Rumble.ini` is the one switch and the game's Feedback option is ignored.
