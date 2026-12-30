/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef _QD_QuickdrawText_H_
#define _QD_QuickdrawText_H_

#include <QD/QD.h>

#ifndef __LP64__
#ifdef __cplusplus
extern "C" {
#endif

typedef Boolean (*StyleRunDirectionProcPtr)(short styleRunIndex, void *dirParam);
typedef StyleRunDirectionProcPtr StyleRunDirectionUPP;

StyleRunDirectionUPP NewStyleRunDirectionUPP(StyleRunDirectionProcPtr userRoutine);
void DisposeStyleRunDirectionUPP(StyleRunDirectionUPP userUPP);
Boolean InvokeStyleRunDirectionUPP(short styleRunIndex, void *dirParam, StyleRunDirectionUPP userUPP);
void MacDrawText(const void *textBuf, short firstByte, short byteCount);
void stdtext(short count, const void *textAddr, const Point *numer, const Point *denom);

typedef short FormatOrder[1];
typedef short *FormatOrderPtr;

void GetFormatOrder(FormatOrderPtr ordering, short firstFormat, short lastFormat, Boolean lineRight,
		StyleRunDirectionUPP rlDirProc, Ptr dirParam);
OSStatus StandardGlyphs(void *dataStream, ByteCount size);

#ifdef __cplusplus
}
#endif
#endif
#endif
