/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// QUIRK: the data symbol lowMem is a block of zero bytes (the contents and the size are a GUESS). The public
// headers do not declare it. What is known is that CarbonCore of macOS 10.14.4 and 26.7.3 (x86_64) exports it as
// data, that its first 32 bytes read as zero in a process that has not touched it, and, from the symbol that
// follows it in the data segment of 26.7.3, that it is at most 3632 bytes long. The block is made larger than
// that, so that a program that reads through it stays inside the object. Evidence: tier 2 for the symbol and the
// zero bytes (black-box observation, vd-upstream/mac-probes/host5-relstring-probe.c), inference for the size.
// Test: tests/src/carboncore_string_compare.c (carboncore_string_compare_guess_lowmem_is_zero)
__attribute__((visibility("default"))) unsigned char lowMem[4096];

#include <CarbonCore/LowMem.h>

// The low-memory globals of Classic that have accessors; see LowMem.h for the initial values.
static SInt16 g_apFontID = 1;
static SInt16 g_sysFontFam = 0;
static unsigned char g_intlSpec[64];

SInt16 LMGetApFontID(void) { return g_apFontID; }
void LMSetApFontID(SInt16 value) { g_apFontID = value; }
SInt16 LMGetApFontIDNoInit(void) { return g_apFontID; }
SInt16 LMGetSysFontFamNoInit(void) { return g_sysFontFam; }
void LMSetSysFontFam(SInt16 value) { g_sysFontFam = value; }
// The system font size is not read by anything here: the call is accepted and has no effect
void LMSetSysFontSize(SInt16 value) { (void) value; }
SInt16 LMGetBootDrive(void) { return -1; }
Ptr LMGetIntlSpec(void) { return (Ptr) g_intlSpec; }
