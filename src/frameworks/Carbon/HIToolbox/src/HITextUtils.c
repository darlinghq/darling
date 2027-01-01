/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#if !__LP64__
#include <HIToolbox/HITextUtils.h>
#include <CarbonCore/MacErrors.h>
#include <limits.h>

OSStatus GetTextAndEncodingFromCFString(CFStringRef inString, BytePtr outText, ByteCount inTextMaxLength,
	ByteCount* outTextLength, TextEncoding* outEncoding)
{
	if (!inString || CFGetTypeID(inString) != CFStringGetTypeID() || !outTextLength || !outEncoding ||
		(!outText && inTextMaxLength))
		return paramErr;
	CFRange input = CFRangeMake(0, CFStringGetLength(inString));
	TextEncoding encoding = GetApplicationTextEncoding();
	CFStringEncoding cfEncoding = GetTextEncodingBase(encoding);
	CFIndex length = 0;

	// GUESS: prefer the application's text encoding, then return UTF-16 when it is lossy.
	if (!CFStringIsEncodingAvailable(cfEncoding) ||
		CFStringGetBytes(inString, input, cfEncoding, 0, false, NULL, 0, &length) != input.length)
	{
		cfEncoding = kCFStringEncodingUnicode;
		encoding = kTextEncodingUnicodeDefault;
		if (CFStringGetBytes(inString, input, cfEncoding, 0, false, NULL, 0, &length) != input.length)
			return kTECUnmappableElementErr;
	}
	*outTextLength = length;
	*outEncoding = encoding;
	if (!outText)
		return noErr;
	if ((ByteCount) length > inTextMaxLength)
		return kTECBufferBelowMinimumSizeErr;

	CFIndex capacity = inTextMaxLength > LONG_MAX ? LONG_MAX : inTextMaxLength;
	return CFStringGetBytes(inString, input, cfEncoding, 0, false, outText, capacity, NULL) == input.length ?
		noErr : kTECUnmappableElementErr;
}
#endif
