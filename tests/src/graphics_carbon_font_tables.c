/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(e) do { if (!(e)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #e); exit(1); } } while (0)

int main(void)
{
	// Helvetica, or the installed font that stands in for it
	CTFontRef helvetica = CTFontCreateWithName(CFSTR("Helvetica"), 12, NULL);
	CHECK(helvetica != NULL);
	CFStringRef postScriptName = CTFontCopyPostScriptName(helvetica);
	CHECK(postScriptName != NULL);
	ATSFontRef font = ATSFontFindFromPostScriptName(postScriptName, kATSOptionFlagsDefault);
	CFRelease(postScriptName);
	CFRelease(helvetica);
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
	// One 16 byte record for each table the header counts, with the 'name' table among them
	ByteCount tables = (ByteCount) (buffer[4] << 8 | buffer[5]), names = 0;
	CHECK(size == 12 + tables * 16);
	for (ByteCount i = 0; i < tables; i++) {
		const UInt8 *tag = buffer + 12 + i * 16;
		if (tag[0] == 'n' && tag[1] == 'a' && tag[2] == 'm' && tag[3] == 'e')
			names++;
	}
	CHECK(names == 1);
	free(buffer);
	CHECK(ATSFontGetVerticalMetrics(font, kATSOptionFlagsDefault, NULL) != noErr);
	puts("ATS font table access passed");
	return 0;
}
