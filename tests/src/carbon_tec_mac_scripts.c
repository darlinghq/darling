// Copyright (C) 2027 Lubos Dolezel
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Text Encoding Converter converts the encodings of Mac scripts other than Roman, and those of ISO 8859, DOS, Windows and
// EUC, to UTF-8 and back. The characters are those of the mapping tables that the Unicode Consortium publishes
// (https://www.unicode.org/Public/MAPPINGS/); macOS 26.7.3 (x86_64) gives the same.
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>

static int failures;

static int convert(TextEncoding from, TextEncoding to, const char *in, const char *want)
{
	TECObjectRef converter = NULL;
	unsigned char out[64];
	ByteCount read = 0, length = 0, more = 0;
	OSStatus status = TECCreateConverter(&converter, from, to);
	if (status == noErr)
		status = TECConvertText(converter, (ConstTextPtr)in, strlen(in), &read, out, sizeof(out), &length);
	if (status == noErr)
		status = TECFlushText(converter, out + length, sizeof(out) - length, &more);
	if (converter)
		TECDisposeConverter(converter);
	length += more;
	if (status == noErr && read == strlen(in) && length == strlen(want) && !memcmp(out, want, length))
		return 1;
	printf("FAIL: %x to %x: status %d, %lu bytes\n", (unsigned)from, (unsigned)to, (int)status, (unsigned long)length);
	failures++;
	return 0;
}

int main(void)
{
	static const struct { TextEncodingBase base; const char *text, *utf8; } samples[] = {
		{ kTextEncodingMacJapanese, "A\x82\xA0\x88\x9F", "A\xE3\x81\x82\xE4\xBA\x9C" },
		{ kTextEncodingMacChineseTrad, "A\xA4\x40", "A\xE4\xB8\x80" },
		{ kTextEncodingMacKorean, "A\xB0\xA1", "A\xEA\xB0\x80" },
		{ kTextEncodingMacGreek, "A\x80\xA1", "A\xC3\x84\xCE\x93" },
		{ kTextEncodingMacCyrillic, "A\x80\x82", "A\xD0\x90\xD0\x92" },
		{ kTextEncodingMacCentralEurRoman, "A\x89\x9E", "A\xC4\x8C\xC4\x9B" },
		{ kTextEncodingMacTurkish, "A\xDA\xDD", "A\xC4\x9E\xC4\xB1" },
		{ kTextEncodingMacUkrainian, "A\x80\xA2", "A\xD0\x90\xD2\x90" },
		{ kTextEncodingISOLatin2, "A\xC8\xEC", "A\xC4\x8C\xC4\x9B" },
		{ kTextEncodingISOLatinCyrillic, "A\xB0", "A\xD0\x90" },
		{ kTextEncodingISOLatin9, "A\xA4", "A\xE2\x82\xAC" },
		{ kTextEncodingDOSLatinUS, "A\x80\x9B", "A\xC3\x87\xC2\xA2" },
		{ kTextEncodingWindowsLatin2, "A\xC8\x80", "A\xC4\x8C\xE2\x82\xAC" },
		{ kTextEncodingWindowsCyrillic, "A\xC0", "A\xD0\x90" },
		{ kTextEncodingEUC_KR, "A\xB0\xA1", "A\xEA\xB0\x80" },
		{ kTextEncodingEUC_CN, "A\xB0\xA1", "A\xE5\x95\x8A" },
		{ kTextEncodingBig5, "A\xA4\x40", "A\xE4\xB8\x80" },
		{ kTextEncodingKOI8_R, "A\xE1", "A\xD0\x90" },
	};
	const TextEncoding utf8 = CreateTextEncoding(kTextEncodingUnicodeDefault, kTextEncodingDefaultVariant, kUnicodeUTF8Format);
	for (unsigned i = 0; i < sizeof(samples) / sizeof(samples[0]); i++)
		if (convert(samples[i].base, utf8, samples[i].text, samples[i].utf8))
			convert(utf8, samples[i].base, samples[i].utf8, samples[i].text);

#if !__LP64__
	// Darling has the list for 32-bit programs only
	TextEncoding list[256];
	ItemCount count = 0;
	if (TECGetAvailableTextEncodings(list, 256, &count) != noErr)
		count = 0;
	for (unsigned i = 0; i < sizeof(samples) / sizeof(samples[0]); i++)
	{
		ItemCount j = 0;
		while (j < count && GetTextEncodingBase(list[j]) != samples[i].base)
			j++;
		if (j == count)
		{
			printf("FAIL: %x is not in the list of available encodings\n", (unsigned)samples[i].base);
			failures++;
		}
	}
#endif

	if (failures)
		return 1;
	printf("PASS\n");
	return 0;
}
