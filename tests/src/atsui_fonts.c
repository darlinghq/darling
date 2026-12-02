/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

// ATSUI fonts: the list of fonts, their names in the Macintosh and Unicode forms, finding a font by name, and the
// conversion between font IDs and QuickDraw's FOND family numbers (32-bit only). The behaviour is the documented one
// (ATSUI Reference, "Working With Fonts"); the fonts are those the system has.

#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static int failures = 0;

static void expect(const char* what, int ok)
{
	if (!ok) {
		printf("FAIL: %s\n", what);
		failures++;
	}
}

int main(void)
{
	ItemCount count = 0;
	expect("ATSUFontCount", ATSUFontCount(&count) == noErr && count > 0);
	if (count == 0)
		return 1;
	ATSUFontID* ids = calloc(count, sizeof(ATSUFontID));
	ItemCount got = 0;
	expect("ATSUGetFontIDs", ATSUGetFontIDs(ids, count, &got) == noErr && got == count);
	expect("the IDs are valid and different", ids[0] != kATSUInvalidFontID && ids[0] != ids[1]);
	ItemCount small = 0;
	ATSUFontID two[2] = {0, 0};
	expect("a short array gets the first IDs and the whole count", ATSUGetFontIDs(two, 2, &small) == noErr && small == count && two[0] == ids[0] && two[1] == ids[1]);

	// Names
	ATSUFontID font = ids[count / 2];
	ItemCount nameCount = 0;
	expect("ATSUCountFontNames", ATSUCountFontNames(font, &nameCount) == noErr && nameCount > 0);
	expect("ATSUCountFontNames of nothing", ATSUCountFontNames(kATSUInvalidFontID, &nameCount) == kATSUInvalidFontErr);
	char family[256], postscript[256];
	ByteCount familyLength = 0, postscriptLength = 0;
	ItemCount index = 99;
	expect("the Macintosh family name", ATSUFindFontName(font, kFontFamilyName, kFontMacintoshPlatform, kFontNoScriptCode, kFontNoLanguageCode,
			sizeof(family), family, &familyLength, &index) == noErr && familyLength > 0 && familyLength < sizeof(family));
	expect("the PostScript name", ATSUFindFontName(font, kFontPostscriptName, kFontNoPlatformCode, kFontNoScriptCode, kFontNoLanguageCode,
			sizeof(postscript), postscript, &postscriptLength, NULL) == noErr && postscriptLength > 0);
	char unicode[512];
	ByteCount unicodeLength = 0;
	expect("the Microsoft family name is UTF-16", ATSUFindFontName(font, kFontFamilyName, kFontMicrosoftPlatform, kFontNoScriptCode, kFontNoLanguageCode,
			sizeof(unicode), unicode, &unicodeLength, NULL) == noErr && unicodeLength == 2 * familyLength);
	expect("a name that is cut to the buffer", ATSUFindFontName(font, kFontFamilyName, kFontMacintoshPlatform, kFontNoScriptCode, kFontNoLanguageCode,
			1, family, &familyLength, NULL) == noErr && familyLength > 1);
	expect("a name of a kind that no font has", ATSUFindFontName(font, 99, kFontNoPlatformCode, kFontNoScriptCode, kFontNoLanguageCode,
			sizeof(unicode), unicode, &unicodeLength, NULL) == kATSUNoFontNameErr);
	// every indexed name can be read
	int readable = 0;
	for (ItemCount i = 0; i < nameCount; i++) {
		FontNameCode code;
		FontPlatformCode platform;
		FontScriptCode script;
		FontLanguageCode language;
		ByteCount length = 0;
		if (ATSUGetIndFontName(font, i, sizeof(unicode), unicode, &length, &code, &platform, &script, &language) == noErr && length > 0)
			readable++;
	}
	expect("ATSUGetIndFontName", readable >= 8 && readable <= (int) nameCount);
	expect("an index out of range", ATSUGetIndFontName(font, nameCount, sizeof(unicode), unicode, &unicodeLength, NULL, NULL, NULL, NULL) == kATSUNoFontNameErr);

	// Finding a font by its name
	ATSUFontID found = 0;
	ATSUFindFontName(font, kFontPostscriptName, kFontMacintoshPlatform, kFontNoScriptCode, kFontNoLanguageCode, sizeof(postscript), postscript, &postscriptLength, NULL);
	expect("ATSUFindFontFromName by PostScript name", ATSUFindFontFromName(postscript, postscriptLength, kFontPostscriptName, kFontMacintoshPlatform,
			kFontNoScriptCode, kFontNoLanguageCode, &found) == noErr && found == font);
	found = 0;
	ATSUFindFontName(font, kFontPostscriptName, kFontMicrosoftPlatform, kFontNoScriptCode, kFontNoLanguageCode, sizeof(unicode), unicode, &unicodeLength, NULL);
	expect("by PostScript name in Unicode", ATSUFindFontFromName(unicode, unicodeLength, kFontNoNameCode, kFontMicrosoftPlatform, kFontNoScriptCode,
			kFontNoLanguageCode, &found) == noErr && found == font);
	found = 123;
	expect("a name that no font has", ATSUFindFontFromName("No Such Font Name", 17, kFontNoNameCode, kFontMacintoshPlatform, kFontNoScriptCode,
			kFontNoLanguageCode, &found) == kATSUInvalidFontErr && found == kATSUInvalidFontID);

	// Variations and instances
	ItemCount variations = 99, instances = 99;
	expect("ATSUCountFontVariations", ATSUCountFontVariations(font, &variations) == noErr && variations < 99);
	expect("ATSUCountFontInstances", ATSUCountFontInstances(font, &instances) == noErr && instances < 99);
	expect("a variation of a font without one", variations > 0 || ATSUGetIndFontVariation(font, 0, NULL, NULL, NULL, NULL) != noErr);
	expect("an instance of a font without one", instances > 0 || ATSUGetFontInstance(font, 0, 0, NULL, NULL, NULL) != noErr);

#ifndef __LP64__
	// FOND family numbers: the Font Manager's number of a family and its style
	short fond = -1;
	Style fondStyle = 99;
	expect("ATSUFontIDtoFOND", ATSUFontIDtoFOND(font, &fond, &fondStyle) == noErr && fondStyle < 4);
	ATSUFontID back = 0;
	Str255 name;
	GetFontName(3, name);
	if (name[0] > 0) {
		ATSUFontID geneva = 0;
		OSStatus status = ATSUFONDtoFontID(3, 0, &geneva);
		expect("ATSUFONDtoFontID gives a font for a known family", status == noErr && geneva != kATSUInvalidFontID);
	}
	{
		// the Font Manager's way to the same fonts
		FMFont fmFont = 0;
		SInt16 intrinsic = -1, family = -1, style = -1;
		expect("FMGetFontFamilyInstanceFromFont", FMGetFontFamilyInstanceFromFont(font, &family, &style) == noErr && family == fond && style == fondStyle);
		if (name[0] > 0)
			expect("FMGetFontFromFontFamilyInstance", FMGetFontFromFontFamilyInstance(3, 0, &fmFont, &intrinsic) == noErr && fmFont != 0 && intrinsic >= 0 && intrinsic < 4);
		expect("FMGetFontFromFontFamilyInstance of a family that does not exist", FMGetFontFromFontFamilyInstance(31000, 0, &fmFont, &intrinsic) == kATSUNoCorrespondingFontErr);
	}
	expect("ATSUFONDtoFontID of a family that does not exist", ATSUFONDtoFontID(31000, 0, &back) == kATSUNoCorrespondingFontErr && back == kATSUInvalidFontID);
#endif
	free(ids);
	if (failures == 0)
		printf("PASS\n");
	return failures ? 1 : 0;
}
