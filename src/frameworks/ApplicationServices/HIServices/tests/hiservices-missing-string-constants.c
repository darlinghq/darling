// Copyright (C) 2026 Lubos Dolezel
//
// Regression test: ApplicationServices exports string constants that the public SDK headers declare and that
// Xcode-era clients import. Without them the executable does not link or load (missing symbol).
// Expected values were observed at runtime by printing each constant on macOS's own ApplicationServices in a test guest.
// Build as a Darwin executable linked against CoreFoundation and ApplicationServices, then run inside Darling.

#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <string.h>

static int failures;

extern CFStringRef kAXFontFamilyKey;
extern CFStringRef kAXFontNameKey;
extern CFStringRef kAXFontSizeKey;
extern CFStringRef kAXFontTextAttribute;
extern CFStringRef kAXForegroundColorTextAttribute;
extern CFStringRef kAXLinkTextAttribute;
extern CFStringRef kAXUnderlineTextAttribute;

static void checkValue(const char *name, CFStringRef actual, const char *expected)
{
	char buf[256];
	if (actual == NULL || !CFStringGetCString(actual, buf, sizeof(buf), kCFStringEncodingUTF8) || strcmp(buf, expected) != 0) {
		printf("FAIL %s\n", name);
		failures++;
	}
}

int main(void)
{
	checkValue("kAXFontFamilyKey", kAXFontFamilyKey, "AXFontFamily");
	checkValue("kAXFontNameKey", kAXFontNameKey, "AXFontName");
	checkValue("kAXFontSizeKey", kAXFontSizeKey, "AXFontSize");
	checkValue("kAXFontTextAttribute", kAXFontTextAttribute, "AXFont");
	checkValue("kAXForegroundColorTextAttribute", kAXForegroundColorTextAttribute, "AXForegroundColor");
	checkValue("kAXLinkTextAttribute", kAXLinkTextAttribute, "AXLink");
	checkValue("kAXUnderlineTextAttribute", kAXUnderlineTextAttribute, "AXUnderline");
	printf(failures ? "FAILED\n" : "PASSED\n");
	return failures != 0;
}
