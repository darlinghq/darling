// Copyright (C) 2026 Lubos Dolezel
//
// C strings in the double-byte Mac script encodings (Japanese, Traditional and Simplified Chinese, Korean) convert
// when they only hold plain ASCII characters, such as hex digits: the single-byte range of those encodings is ASCII.
// Bytes above 0x7F (the double-byte part) have no mapping here and fail like any unavailable encoding.
//
// Contract: CFString Reference (CFStringCreateWithCString, CFStringAppendCString, CFStringCreateMutable;
// CFStringBuiltInEncodings / CFStringEncodingExt.h). Prints a line for each check and PASS or FAIL at the end.
#include <CoreFoundation/CoreFoundation.h>
#include <stdarg.h>
#include <stdio.h>

static int g_failures;

static void expect(int ok, const char* format, ...)
{
	va_list args;
	va_start(args, format);
	printf("%s: ", ok ? "ok" : "FAIL");
	vprintf(format, args);
	printf("\n");
	va_end(args);
	if (!ok)
		g_failures++;
}

int main(void)
{
	static const CFStringEncoding encodings[] = {
		kCFStringEncodingMacJapanese, kCFStringEncodingMacChineseTrad, kCFStringEncodingMacKorean,
		kCFStringEncodingMacChineseSimp,
	};

	for (size_t i = 0; i < sizeof encodings / sizeof *encodings; i++) {
		CFStringEncoding encoding = encodings[i];

		CFStringRef text = CFStringCreateWithCString(NULL, "3c3f786d6c 20Hello, World!", encoding);
		expect(text && CFStringCompare(text, CFSTR("3c3f786d6c 20Hello, World!"), 0) == kCFCompareEqualTo,
			"encoding %d: an ASCII C string converts", (int)encoding);

		// appending one character at a time (hex digits of a data blob)
		CFMutableStringRef hex = CFStringCreateMutable(NULL, 16);
		for (int n = 0; n < 8; n++) {
			CFStringAppendCString(hex, "a", encoding);
			CFStringAppendCString(hex, "5", encoding);
		}
		expect(CFStringGetLength(hex) == 16 && CFStringCompare(hex, CFSTR("a5a5a5a5a5a5a5a5"), 0) == kCFCompareEqualTo,
			"encoding %d: CFStringAppendCString appends ASCII characters", (int)encoding);

		CFStringRef high = CFStringCreateWithCString(NULL, "\x93\xfa\x96\x7b", encoding);
		expect(high == NULL, "encoding %d: double-byte text, which has no mapping here, is refused", (int)encoding);
		if (text)
			CFRelease(text);
		if (high)
			CFRelease(high);
		CFRelease(hex);
	}

	// the converters of other encodings are not affected
	CFStringRef latin = CFStringCreateWithCString(NULL, "caf\xe9", kCFStringEncodingISOLatin1);
	expect(latin && CFStringGetLength(latin) == 4 && CFStringGetCharacterAtIndex(latin, 3) == 0xe9, "ISO Latin 1 still converts");
	if (latin)
		CFRelease(latin);

	printf("%s\n", g_failures ? "FAIL" : "PASS");
	return g_failures ? 1 : 0;
}
