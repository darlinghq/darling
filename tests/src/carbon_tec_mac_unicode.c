// Copyright (C) 2027 Lubos Dolezel
// SPDX-License-Identifier: GPL-3.0-or-later
//
// kTextEncodingMacUnicode (0x7E) in the Text Encoding Converter: it is Unicode as kTextEncodingUnicodeDefault is, as source and
// destination, while its neighbours are refused and the Unicode Converter refuses it too. Covers the quirk of
// TextEncodingConverter.cpp, isConverterUnicodeBase(). The results are those of macOS 26.7.3 (x86_64) and 27.3 (arm64).
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>

static int failures;

static void check(const char *what, int ok)
{
	if (!ok)
	{
		printf("FAIL: %s\n", what);
		failures++;
	}
}

static void convert(const char *what, TextEncoding from, TextEncoding to, const void *in, ByteCount inLength, const void *want,
	ByteCount wantLength)
{
	TECObjectRef converter = NULL;
	unsigned char out[64];
	ByteCount read = 0, length = 0, more = 0;
	OSStatus status = TECCreateConverter(&converter, from, to);
	if (status == noErr)
		status = TECConvertText(converter, in, inLength, &read, out, sizeof(out), &length);
	if (status == noErr)
		status = TECFlushText(converter, out + length, sizeof(out) - length, &more);
	length += more;
	if (status != noErr || read != inLength || length != wantLength || memcmp(out, want, wantLength))
	{
		printf("FAIL: %s, %08x to %08x: status %d, %lu bytes read, %lu written\n", what, (unsigned) from, (unsigned) to, (int) status,
			(unsigned long) read, (unsigned long) length);
		failures++;
	}
	if (converter)
		TECDisposeConverter(converter);
}

static OSStatus create(TextEncoding from, TextEncoding to)
{
	TECObjectRef converter = NULL;
	const OSStatus status = TECCreateConverter(&converter, from, to);
	if (converter)
		TECDisposeConverter(converter);
	return status;
}

int main(void)
{
	// "A", e with an acute accent and the Euro sign; the decomposed form has no Euro sign
	static const UniChar utf16[] = { 'A', 0xE9, 0x20AC };
	static const unsigned char roman[] = { 'A', 0x8E, 0xDB };
	static const unsigned char utf8[] = { 'A', 0xC3, 0xA9, 0xE2, 0x82, 0xAC };
	static const unsigned char decomposed[] = { 'A', 'e', 0xCC, 0x81 };
	const TextEncoding macRoman = kTextEncodingMacRoman;
	const TextEncoding unicode = CreateTextEncoding(kTextEncodingMacUnicode, kTextEncodingDefaultVariant, kUnicodeUTF16Format);
	const TextEncoding unicode8 = CreateTextEncoding(kTextEncodingMacUnicode, kTextEncodingDefaultVariant, kUnicodeUTF8Format);
	const TextEncoding other = CreateTextEncoding(kTextEncodingUnicodeDefault, kTextEncodingDefaultVariant, kUnicodeUTF16Format);
	const TextEncoding other8 = CreateTextEncoding(kTextEncodingUnicodeDefault, kTextEncodingDefaultVariant, kUnicodeUTF8Format);

	check("the constant", kTextEncodingMacUnicode == 0x7E);
	convert("UTF-16 to UTF-8", unicode, unicode8, utf16, sizeof(utf16), utf8, sizeof(utf8));
	convert("UTF-8 to UTF-16", unicode8, unicode, utf8, sizeof(utf8), utf16, sizeof(utf16));
	convert("MacRoman to UTF-8", macRoman, unicode8, roman, sizeof(roman), utf8, sizeof(utf8));
	convert("MacRoman to UTF-16", macRoman, unicode, roman, sizeof(roman), utf16, sizeof(utf16));
	convert("UTF-8 to MacRoman", unicode8, macRoman, utf8, sizeof(utf8), roman, sizeof(roman));
	convert("UTF-16 to MacRoman", unicode, macRoman, utf16, sizeof(utf16), roman, sizeof(roman));
	convert("to the default base", unicode, other8, utf16, sizeof(utf16), utf8, sizeof(utf8));
	convert("from the default base", other, unicode8, utf16, sizeof(utf16), utf8, sizeof(utf8));
	convert("the decomposed variant", unicode, CreateTextEncoding(kTextEncodingMacUnicode, kUnicodeCanonicalDecompVariant, kUnicodeUTF8Format),
		utf16, 4, decomposed, sizeof(decomposed));
	convert("the HFS Plus decomposed variant", unicode,
		CreateTextEncoding(kTextEncodingMacUnicode, kUnicodeHFSPlusDecompVariant, kUnicodeUTF8Format), utf16, 4, decomposed,
		sizeof(decomposed));
	convert("the composed variant", unicode, CreateTextEncoding(kTextEncodingMacUnicode, kUnicodeCanonicalCompVariant, kUnicodeUTF8Format),
		utf16, 4, utf8, 3);

	check("0x7D is refused", create(0x7D, other) == kTextUnsupportedEncodingErr && create(macRoman, 0x7D) == kTextUnsupportedEncodingErr);
	check("0x7F is refused", create(0x7F, other) == kTextUnsupportedEncodingErr && create(macRoman, 0x7F) == kTextUnsupportedEncodingErr);

	TextToUnicodeInfo toUnicode = NULL;
	UnicodeToTextInfo fromUnicode = NULL;
	check("CreateTextToUnicodeInfoByEncoding refuses it", CreateTextToUnicodeInfoByEncoding(unicode, &toUnicode) == kTextUnsupportedEncodingErr);
	check("CreateUnicodeToTextInfoByEncoding refuses it", CreateUnicodeToTextInfoByEncoding(unicode, &fromUnicode) == kTextUnsupportedEncodingErr);

#if !__LP64__
	// The names, which Darling has for 32-bit programs only
	static const struct { TextEncodingFormat format; const char *name; SInt32 mib; } names[] = {
		{ kUnicodeUTF16Format, "UTF-16", 1015 }, { kUnicodeUTF7Format, "UTF-7", 1012 }, { kUnicodeUTF8Format, "UTF-8", 106 },
	};
	for (unsigned i = 0; i < sizeof(names) / sizeof(names[0]); i++)
	{
		const TextEncoding encoding = CreateTextEncoding(kTextEncodingMacUnicode, kTextEncodingDefaultVariant, names[i].format);
		Str255 name;
		SInt32 mib = 0;
		TECSnifferObjectRef sniffer = NULL;
		ItemCount count = 0;
		check("TECGetTextEncodingInternetName", TECGetTextEncodingInternetName(encoding, name) == noErr && name[0] == strlen(names[i].name)
			&& !memcmp(name + 1, names[i].name, name[0]));
		check("TECCopyTextEncodingInternetNameAndMIB",
			TECCopyTextEncodingInternetNameAndMIB(encoding, kTECInternetNameDefaultUsageMask, NULL, &mib) == noErr && mib == names[i].mib);
		check("TECCreateSniffer", TECCreateSniffer(&sniffer, &encoding, 1) == noErr && sniffer != NULL);
		if (sniffer)
			TECDisposeSniffer(sniffer);
		check("TECCountDestinationTextEncodings", TECCountDestinationTextEncodings(encoding, &count) == noErr && count > 0);
	}
	TextEncoding best = 0, alternate = 0;
	check("NearestMacTextEncodings refuses it as it does Unicode", NearestMacTextEncodings(unicode, &best, &alternate) == paramErr
		&& best == kTextEncodingUnknown && alternate == kTextEncodingUnknown);
#endif

	if (failures)
		return 1;
	printf("PASS\n");
	return 0;
}
