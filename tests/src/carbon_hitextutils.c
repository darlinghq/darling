/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "carbon_hiview_check.h"

int main(void)
{
	UInt8 bytes[] = { 0xff, 0xff, 0xff, 0xff };
	ByteCount length = 0;
	TextEncoding encoding;
	CHECK(GetTextAndEncodingFromCFString(CFSTR("abc"), bytes, 3, &length, &encoding) == noErr);
	CHECK(length == 3 && bytes[0] == 'a' && bytes[1] == 'b' && bytes[2] == 'c' && bytes[3] == 0xff);
	CHECK(GetTextAndEncodingFromCFString(CFSTR("abc"), bytes, 1, &length, &encoding) != noErr);
	return 0;
}
