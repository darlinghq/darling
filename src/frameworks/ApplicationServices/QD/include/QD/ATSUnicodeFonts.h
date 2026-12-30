/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef _QD_ATSUnicodeFonts_H_
#define _QD_ATSUnicodeFonts_H_

#include <ATS/ATSUnicode.h>

#ifndef __LP64__
#ifdef __cplusplus
extern "C" {
#endif

typedef UInt16 ATSUVerticalCharacterType;
enum { kATSUStronglyHorizontal = 0, kATSUStronglyVertical = 1 };

OSStatus ATSUCountFontTracking(ATSUFontID iFontID, ATSUVerticalCharacterType iCharacterOrientation, ItemCount *oTrackingCount);
OSStatus ATSUGetIndFontTracking(ATSUFontID iFontID, ATSUVerticalCharacterType iCharacterOrientation,
		ItemCount iTrackIndex, Fixed *oFontTrackingValue, FontNameCode *oNameCode);
OSStatus ATSUGetFontVariationNameCode(ATSUFontID iFontID, ATSUFontVariationAxis iAxis, FontNameCode *oNameCode);

#ifdef __cplusplus
}
#endif
#endif
#endif
