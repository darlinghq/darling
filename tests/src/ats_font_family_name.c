// CFLAGS: -framework ApplicationServices
// Copyright (C) 2026 Lubos Dolezel
//
// ATSFontFamilyFindFromName and ATSFontFamilyGetName: the name of a family found by name, and the results for bad
// arguments (those of macOS 26.7.3, black-box observation). Prints OK, or the failures with a non-zero status.
#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>

static int failures;

static void expect(int ok, const char* what)
{
	if (!ok)
	{
		printf("FAIL: %s\n", what);
		failures++;
	}
}

int main(void)
{
	// a family of the host's fonts, whatever they are: the first with a plain ASCII name
	CFArrayRef families = CTFontManagerCopyAvailableFontFamilyNames();
	CFStringRef wanted = NULL;
	for (CFIndex i = 0; families && i < CFArrayGetCount(families) && !wanted; i++)
	{
		CFStringRef candidate = CFArrayGetValueAtIndex(families, i);
		char ascii[256];
		if (CFStringGetCString(candidate, ascii, sizeof(ascii), kCFStringEncodingASCII) && ascii[0] != '.')
			wanted = candidate;
	}
	if (!wanted)
	{
		printf("FAIL: no font family\n");
		return 1;
	}

	ATSFontFamilyRef family = ATSFontFamilyFindFromName(wanted, kATSOptionFlagsDefault);
	CFStringRef name = NULL;
	expect(family != (ATSFontFamilyRef) -1, "family found");
	expect(ATSFontFamilyGetName(family, kATSOptionFlagsDefault, &name) == noErr, "get the name");
	expect(name && CFStringCompare(name, wanted, kCFCompareCaseInsensitive) == kCFCompareEqualTo,
		"the name is the one asked for");
	if (name)
		CFRelease(name);
	expect(ATSFontFamilyGetName(family, kATSOptionFlagsDefault, NULL) == noErr, "no name pointer");
	expect(ATSFontFamilyFindFromName(CFSTR("No Such Family Xq"), kATSOptionFlagsDefault) == (ATSFontFamilyRef) -1,
		"unknown family");
	name = NULL;
	expect(ATSFontFamilyGetName(0, kATSOptionFlagsDefault, &name) == paramErr && !name, "reference 0");
	expect(ATSFontFamilyGetName(0x7ffffff, kATSOptionFlagsDefault, &name) == paramErr && !name, "unknown reference");

	printf(failures ? "FAILED\n" : "OK\n");
	return failures != 0;
}
