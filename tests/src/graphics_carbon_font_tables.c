/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(e) do { if (!(e)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #e); exit(1); } } while (0)

int main(void)
{
	CTFontRef defaultFont = CTFontCreateUIFontForLanguage(kCTFontUIFontSystem, 12, NULL);
	CHECK(defaultFont != NULL);
	CFStringRef postScriptName = CTFontCopyPostScriptName(defaultFont);
	CHECK(postScriptName != NULL);
	ATSFontRef font = ATSFontFindFromPostScriptName(postScriptName, kATSOptionFlagsDefault);
	CFRelease(postScriptName);
	CFRelease(defaultFont);
	CHECK(font != kATSFontRefUnspecified);

	CFStringRef name;
	CHECK(ATSFontGetName(font, kATSOptionFlagsDefault, &name) == noErr && CFStringGetLength(name) > 0);
	CFRelease(name);
	CHECK(ATSFontGetName(font, kATSOptionFlagsDefault, NULL) != noErr);
	ByteCount size = 0, actual = 0;
	CHECK(ATSFontGetTableDirectory(font, 0, NULL, &size) == noErr && size >= 12);
	UInt8 *buffer = malloc(size);
	CHECK(buffer != NULL);
	CHECK(ATSFontGetTableDirectory(font, size, buffer, &actual) == noErr && actual == size);
	CHECK(ATSFontGetTableDirectory(font, size, buffer, NULL) != noErr);
	free(buffer);
	CHECK(ATSFontGetVerticalMetrics(font, kATSOptionFlagsDefault, NULL) != noErr);
	puts("ATS font table access passed");
	return 0;
}
