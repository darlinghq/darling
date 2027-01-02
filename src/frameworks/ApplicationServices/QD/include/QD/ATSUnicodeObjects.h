/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef _QD_ATSUnicodeObjects_H_
#define _QD_ATSUnicodeObjects_H_

#include <ATS/ATSUnicode.h>

#ifndef __LP64__
#ifdef __cplusplus
extern "C" {
#endif

typedef UniChar **UniCharArrayHandle;

typedef struct OpaqueATSUFontFallbacks *ATSUFontFallbacks;
typedef UInt16 ATSUTabType;
enum { kATSULeftTab, kATSUCenterTab, kATSURightTab, kATSUDecimalTab, kATSUNumberTabTypes };
#pragma pack(push, 2)
typedef struct ATSUTab {
	ATSUTextMeasurement tabPosition;
	ATSUTabType tabType;
} ATSUTab;
#pragma pack(pop)
typedef UInt32 BslnBaselineClass;
typedef Fixed BslnBaselineRecord[32];
enum {
	kBSLNRomanBaseline = 0, kBSLNIdeographicCenterBaseline = 1, kBSLNIdeographicLowBaseline = 2,
	kBSLNHangingBaseline = 3, kBSLNMathBaseline = 4, kBSLNLastBaseline = 31, kBSLNNumBaselineClasses = 32,
	kBSLNNoBaselineOverride = 255
};

OSStatus ATSUCalculateBaselineDeltas(ATSUStyle iStyle, BslnBaselineClass iBaselineClass, BslnBaselineRecord oBaselineDeltas);
OSStatus ATSUSetTabArray(ATSUTextLayout iTextLayout, const ATSUTab iTabs[], ItemCount iTabCount);
OSStatus ATSUGetTabArray(ATSUTextLayout iTextLayout, ItemCount iMaxTabCount, ATSUTab oTabs[], ItemCount *oTabCount);
OSStatus ATSUCreateFontFallbacks(ATSUFontFallbacks *oFontFallback);
OSStatus ATSUDisposeFontFallbacks(ATSUFontFallbacks iFontFallbacks);
OSStatus ATSUSetObjFontFallbacks(ATSUFontFallbacks iFontFallbacks, ItemCount iFontFallbacksCount,
		const ATSUFontID iFonts[], ATSUFontFallbackMethod iFontFallbackMethod);
OSStatus ATSUGetObjFontFallbacks(ATSUFontFallbacks iFontFallbacks, ItemCount iMaxFontFallbacksCount, ATSUFontID oFonts[],
		ATSUFontFallbackMethod *oFontFallbackMethod, ItemCount *oActualFallbacksCount);
OSStatus ATSUCreateTextLayoutWithTextHandle(UniCharArrayHandle iText, UniCharArrayOffset iTextOffset, UniCharCount iTextLength, UniCharCount iTextTotalLength, ItemCount iNumberOfRuns, const UniCharCount iRunLengths[], ATSUStyle iStyles[], ATSUTextLayout *oTextLayout);
OSStatus ATSUSetTextHandleLocation(ATSUTextLayout iTextLayout, UniCharArrayHandle iText, UniCharArrayOffset iTextOffset, UniCharCount iTextLength, UniCharCount iTextTotalLength);
OSStatus ATSUIdle(ATSUTextLayout iTextLayout);

#ifdef __cplusplus
}
#endif
#endif
#endif
