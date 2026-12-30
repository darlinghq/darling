/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "carbon_hiview_check.h"

int main(void)
{
	HIArchiveRef encoder = NULL, decoder = NULL;
	CFDataRef bytes = NULL;
	SInt32 number = 32769, returned = 0;
	Boolean boolean = false;
	CFTypeRef value = NULL;
	CHECK(HIArchiveCreateForEncoding(&encoder) == noErr);
	CHECK(CFGetTypeID(encoder) == HIArchiveGetTypeID());
	CHECK(HIArchiveEncodeBoolean(encoder, CFSTR("bool"), true) == noErr);
	CHECK(HIArchiveEncodeNumber(encoder, CFSTR("number"), kCFNumberSInt32Type, &number) == noErr);
	CHECK(HIArchiveEncodeCFType(encoder, CFSTR("string"), CFSTR("value")) == noErr);
	CHECK(HIArchiveCopyEncodedData(encoder, &bytes) == noErr && bytes && CFDataGetLength(bytes) > 0);
	CHECK(HIArchiveEncodeBoolean(encoder, CFSTR("late"), false) == hiArchiveEncodingCompleteErr);
	CHECK(HIArchiveCreateForDecoding(bytes, 0, &decoder) == noErr);
	CHECK(HIArchiveDecodeBoolean(decoder, CFSTR("bool"), &boolean) == noErr && boolean);
	CHECK(HIArchiveDecodeBoolean(decoder, CFSTR("missing"), &boolean) == hiArchiveKeyNotAvailableErr);
	CHECK(HIArchiveDecodeNumber(decoder, CFSTR("number"), kCFNumberSInt32Type, &returned) == noErr && returned == number);
	CHECK(HIArchiveCopyDecodedCFType(decoder, CFSTR("string"), &value) == noErr && CFEqual(value, CFSTR("value")));
	CFRelease(value);
	CFRelease(decoder);
	CFRelease(bytes);
	CFRelease(encoder);
	return 0;
}
