/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef _QD_ATSUnicodeTypes_H_
#define _QD_ATSUnicodeTypes_H_

#include <ATS/ATSUnicode.h>

#ifndef __LP64__
#ifdef __cplusplus
extern "C" {
#endif

typedef Boolean (*RedrawBackgroundProcPtr)(ATSUTextLayout iLayout, UniCharArrayOffset iTextOffset,
		UniCharCount iTextLength, ATSTrapezoid iUnhighlightArea[], ItemCount iTrapezoidCount);
typedef RedrawBackgroundProcPtr RedrawBackgroundUPP;

RedrawBackgroundUPP NewRedrawBackgroundUPP(RedrawBackgroundProcPtr userRoutine);
void DisposeRedrawBackgroundUPP(RedrawBackgroundUPP userUPP);
Boolean InvokeRedrawBackgroundUPP(ATSUTextLayout iLayout, UniCharArrayOffset iTextOffset, UniCharCount iTextLength, ATSTrapezoid iUnhighlightArea[], ItemCount iTrapezoidCount, RedrawBackgroundUPP userUPP);

#ifdef __cplusplus
}
#endif
#endif
#endif
