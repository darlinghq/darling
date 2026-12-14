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

#ifndef LOWMEM_H_
#define LOWMEM_H_
#include "MacTypes.h"

#ifdef __cplusplus
extern "C" {
#endif

// Accessors of the low-memory globals of Classic that CarbonCore keeps as ordinary variables. The first value of each is
// the one of a Mac OS 9 system at start (inference, no public source): the application font is 1, the system font is
// family 0 at 12 points, the boot volume is -1 (the volume of the system).
SInt16 LMGetApFontID(void);
void LMSetApFontID(SInt16 value);
// The same value; the NoInit variants of the private interface read it without setting up the Script Manager first
SInt16 LMGetApFontIDNoInit(void);
SInt16 LMGetSysFontFamNoInit(void);
void LMSetSysFontFam(SInt16 value);
void LMSetSysFontSize(SInt16 value);
SInt16 LMGetBootDrive(void);
// A pointer to the international resources in use (always a block of zero bytes here)
Ptr LMGetIntlSpec(void);

#ifdef __cplusplus
}
#endif

#endif
