/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// The Text Encoding Converter and the Unicode bases that name a version of the standard: UTF-8 asked for as
// kTextEncodingUnicodeV2_0 is UTF-8. The accepted and refused bases are those of Mac OS X 10.14.4.

#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>

static int failures;

static void check(const char *what, unsigned base, int ok) {
	if (!ok) {
		printf("FAIL: %s, base 0x%x\n", what, base);
		failures++;
	}
}

int main(void) {
	static const unsigned accepted[] = { 0x100, 0x103, 0x104, 0x105, 0x106, 0x108, 0x10a, 0x10b, 0x10d, 0x10e,
		0x110, 0x111, 0x112, 0x113, 0x114, 0x115 };
	static const unsigned refused[] = { 0x101, 0x102, 0x107, 0x109, 0x10c, 0x10f, 0x116, 0x12f };
	const unsigned char roman[] = { 'A', 0x8e }; // "A" and e with an acute accent in Mac Roman
	const unsigned char utf8[] = { 'A', 0xc3, 0xa9 };
	TextEncoding macRoman = CreateTextEncoding(kTextEncodingMacRoman, kTextEncodingDefaultVariant, kTextEncodingDefaultFormat);

	for (unsigned i = 0; i < sizeof(accepted) / sizeof(accepted[0]); i++) {
		TextEncoding unicode = CreateTextEncoding(accepted[i], kTextEncodingDefaultVariant, kUnicodeUTF8Format);
		for (int back = 0; back < 2; back++) {
			TECObjectRef converter = NULL;
			unsigned char out[16];
			ByteCount in = 0, length = 0;
			OSStatus status = TECCreateConverter(&converter, back ? unicode : macRoman, back ? macRoman : unicode);
			check("TECCreateConverter", accepted[i], status == noErr && converter != NULL);
			if (status != noErr)
				continue;
			const unsigned char *from = back ? utf8 : roman, *want = back ? roman : utf8;
			ByteCount fromLength = back ? sizeof(utf8) : sizeof(roman), wantLength = back ? sizeof(roman) : sizeof(utf8);
			status = TECConvertText(converter, from, fromLength, &in, out, sizeof(out), &length);
			check("TECConvertText", accepted[i], status == noErr && in == fromLength && length == wantLength
				&& memcmp(out, want, wantLength) == 0);
			TECDisposeConverter(converter);
		}
	}

	for (unsigned i = 0; i < sizeof(refused) / sizeof(refused[0]); i++) {
		TextEncoding unicode = CreateTextEncoding(refused[i], kTextEncodingDefaultVariant, kUnicodeUTF8Format);
		TECObjectRef converter = NULL;
		check("a refused destination", refused[i],
			TECCreateConverter(&converter, macRoman, unicode) == kTextUnsupportedEncodingErr);
		check("a refused source", refused[i],
			TECCreateConverter(&converter, unicode, macRoman) == kTextUnsupportedEncodingErr);
	}

	printf("%s\n", failures ? "FAIL" : "PASS");
	return failures != 0;
}
