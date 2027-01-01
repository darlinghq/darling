/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef _HITOOLBOX_HISHAPE_H_
#define _HITOOLBOX_HISHAPE_H_

#include <HIServices/HIShape.h>

#ifdef __cplusplus
extern "C" {
#endif

#if !__LP64__
OSStatus HIShapeSetQDClip(HIShapeRef inShape, CGrafPtr inPort);
#endif

#ifdef __cplusplus
}
#endif

#endif
