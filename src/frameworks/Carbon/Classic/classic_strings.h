/* SPDX-License-Identifier: GPL-3.0-only */
/* The string traps of the Operating System Utilities, with the strings given as text and a length (no length byte): _CmpString (0xA03C,
   Pascal EqualString), _RelString (0xA050) and _UprString (0xA054, Pascal UpperString).

   Inside Macintosh: Text, Chapter 5, "EqualString", "RelString" and "UpperString" (the registers and the macro modifiers):

       _CmpString / _RelString   A0 the first string's first character, A1 the second's; D0 the first length in the high word and the
                                 second in the low word. Result in D0: _CmpString 0 if the strings are equal, 1 if not; _RelString -1, 0 or 1
                                 for first less than, equal to or greater than the second. The modifier ,MARKS (trap-word bit 9) says
                                 diacritical marks count (diacSens TRUE) and ,CASE (bit 10) that case counts (caseSens TRUE); without
                                 them both are ignored.
       _UprString                A0 the string's first character, D0 its length (a word). The modifier ,MARKS (bit 9) says diacritical marks
                                 are removed (diacSens FALSE); without it they stay.

   The comparison and the conversion are Darling's EqualString, RelString and UpperString of CarbonCore (Pascal strings of up to 255 bytes), which
   the caller gives in `ops`; a longer text is passed through them in pieces of 255 bytes. The trap word is the one the dispatcher puts in
   the low word of D1 (classic_dispatch.s). */
#ifndef CLASSIC_STRINGS_H
#define CLASSIC_STRINGS_H

#include <stdint.h>

#include "classic_glue.h"

/* The Darling functions behind the traps, on Pascal strings (a length byte, then the characters). equal returns nonzero for equal strings. */
struct classic_strings_ops {
	int (*equal)(const uint8_t *a, const uint8_t *b, int case_sens, int diac_sens);
	int (*rel)(const uint8_t *a, const uint8_t *b, int case_sens, int diac_sens);
	void (*upper)(uint8_t *s, int diac_sens);
};

/* Serves the trap whose word is `word` (low byte 0x3C, 0x50 or 0x54, the flag bits as above) on the registers, and returns 1; returns 0 for any
   other word, leaving the registers alone. The caller returns from the trap (RTS). */
int classic_strings(const struct classic_glue_env *env, struct classic_regs *regs, uint16_t word, const struct classic_strings_ops *ops);

#endif
