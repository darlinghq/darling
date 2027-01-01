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

// A retained Core Text descriptor for an active font ID.
ATS_HIDDEN CTFontDescriptorRef ATSFontCopyDescriptorFromID(ATSUFontID id);
ATS_HIDDEN Boolean ATSFontIDIsActive(ATSUFontID id);
// The ID of the font that a Core Text font is, or kATSUInvalidFontID
ATS_HIDDEN ATSUFontID ATSFontIDFromCTFont(CTFontRef font);
// A name of the font as a CFString (retained for the caller): one of the kFont...Name codes, or NULL
ATS_HIDDEN CFStringRef ATSFontCopyNameString(ATSUFontID id, FontNameCode code);
// Whether the font has the feature type and takes one selector of it at a time
ATS_HIDDEN Boolean ATSFontFeatureIsExclusive(ATSUFontID id, ATSUFontFeatureType type);

// The Core Text font selected by a style, retained for the caller.
ATS_HIDDEN CTFontRef ATSMakeStyleFont(ATSUStyle style);
ATS_HIDDEN Boolean ATSStyleIsValid(ATSUStyle style);

#ifndef __LP64__
ATS_HIDDEN OSStatus ATSRefreshFontRegistry(Boolean notify, ATSFontNotifyAction action, void *info);
ATS_HIDDEN Boolean ATSFontInContext(ATSFontRef font, ATSFontContext context);
ATS_HIDDEN void ATSQueueFontQuery(CFStringRef key, CFStringRef name);
#endif

#endif
