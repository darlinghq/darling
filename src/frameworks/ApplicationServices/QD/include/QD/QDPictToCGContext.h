/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef _QD_QDPictToCGContext_H_
#define _QD_QDPictToCGContext_H_

#include <CoreGraphics/CoreGraphics.h>
#include <MacTypes.h>

#ifndef __LP64__
#ifdef __cplusplus
extern "C" {
#endif

typedef struct QDPict *QDPictRef;

QDPictRef QDPictCreateWithProvider(CGDataProviderRef provider);
QDPictRef QDPictCreateWithURL(CFURLRef url);
QDPictRef QDPictRetain(QDPictRef pictRef);
void QDPictRelease(QDPictRef pictRef);
CGRect QDPictGetBounds(QDPictRef pictRef);
void QDPictGetResolution(QDPictRef pictRef, float *xRes, float *yRes);
OSStatus QDPictDrawToCGContext(CGContextRef ctx, CGRect rect, QDPictRef pictRef);

#ifdef __cplusplus
}
#endif
#endif
#endif
