/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef _CC_TEXTENCODINGINTERNAL_H
#define _CC_TEXTENCODINGINTERNAL_H

#include <CarbonCore/TextCommon.h>

// Whether base is kTextEncodingUnicodeDefault or a version of the standard that the converter accepts.
__attribute__((visibility("hidden"))) bool isUnicodeVersionBase(TextEncodingBase base);
// The same and kTextEncodingMacUnicode, which the Text Encoding Converter and the functions for names of encodings take
// for kTextEncodingUnicodeDefault. The Unicode Converter refuses it (the results of CreateTextToUnicodeInfoByEncoding).
__attribute__((visibility("hidden"))) bool isConverterUnicodeBase(TextEncodingBase base);

#endif
