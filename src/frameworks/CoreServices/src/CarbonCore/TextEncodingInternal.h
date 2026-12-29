/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef _CC_TEXTENCODINGINTERNAL_H
#define _CC_TEXTENCODINGINTERNAL_H

#include <CarbonCore/TextCommon.h>

// Whether base is kTextEncodingUnicodeDefault or a version of the standard that the converter accepts.
__attribute__((visibility("hidden"))) bool isUnicodeVersionBase(TextEncodingBase base);

#endif
