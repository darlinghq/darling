/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// What the parts of ATS share: the registry of fonts (ATSFonts.c) as ATSUI (ATSUI.c) needs it.
#ifndef _ATS_INTERNAL_H_
#define _ATS_INTERNAL_H_

#include <ATS/ATS.h>
#include <CoreText/CoreText.h>

#define ATS_HIDDEN __attribute__((visibility("hidden")))

// The ID of a font, whose number is its position in the list of the fonts that Core Text knows (sorted by PostScript
// name), plus one. The descriptor of an ID that is valid (not retained: the registry keeps it), or NULL.
ATS_HIDDEN CTFontDescriptorRef ATSFontDescriptorFromID(ATSUFontID id);
// The ID of the font that a Core Text font is, or kATSUInvalidFontID
ATS_HIDDEN ATSUFontID ATSFontIDFromCTFont(CTFontRef font);
// A name of the font as a CFString (retained for the caller): one of the kFont...Name codes, or NULL
ATS_HIDDEN CFStringRef ATSFontCopyNameString(ATSUFontID id, FontNameCode code);
// Whether the font has the feature type and takes one selector of it at a time
ATS_HIDDEN Boolean ATSFontFeatureIsExclusive(ATSUFontID id, ATSUFontFeatureType type);

#endif
