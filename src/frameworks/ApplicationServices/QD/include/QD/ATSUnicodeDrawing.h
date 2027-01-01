/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef _QD_ATSUnicodeDrawing_H_
#define _QD_ATSUnicodeDrawing_H_

#include <ATS/ATSUnicode.h>

#ifndef __LP64__
#ifdef __cplusplus
extern "C" {
#endif

OSStatus ATSUMeasureText(ATSUTextLayout iTextLayout, UniCharArrayOffset iLineStart, UniCharCount iLineLength, ATSUTextMeasurement *oTextBefore, ATSUTextMeasurement *oTextAfter, ATSUTextMeasurement *oAscent, ATSUTextMeasurement *oDescent);

#ifdef __cplusplus
}
#endif
#endif
#endif
