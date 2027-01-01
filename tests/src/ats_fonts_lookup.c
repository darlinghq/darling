/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 * Copyright (C) 2026 Georgii Dryndin (zitaker)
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

// Apple Type Services for Fonts: finding a font by its PostScript name, the PostScript name of a font, a font table,
// the generation count of the font database and the subscription to font notifications. The behaviour is the documented
// one (Apple Type Services for Fonts Reference, ATSFont.h); the fonts are those the system has.

#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures = 0;

static void expect(const char* what, int ok)
{
	if (!ok) {
		printf("FAIL: %s\n", what);
		failures++;
	}
}

static void callback(ATSFontNotificationInfoRef info, void* refCon)
{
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

	// PostScript names: every font maps to its name and back
	ATSFontRef font = kATSFontRefUnspecified;
	CFStringRef name = NULL;
	expect("the PostScript name of a font", ATSFontGetPostScriptName(ids[0], kATSOptionFlagsDefault, &name) == noErr && name != NULL);
	if (name) {
		font = ATSFontFindFromPostScriptName(name, kATSOptionFlagsDefault);
		expect("the font of that PostScript name is the font", font == ids[0]);
		CFRelease(name);
	}
	CFStringRef unknown = CFSTR("No-Such-Font-PostScript-Name");
	expect("an unknown PostScript name gives kATSFontRefUnspecified", ATSFontFindFromPostScriptName(unknown, kATSOptionFlagsDefault) == kATSFontRefUnspecified);
	expect("a NULL PostScript name gives kATSFontRefUnspecified", ATSFontFindFromPostScriptName(NULL, kATSOptionFlagsDefault) == kATSFontRefUnspecified);
	name = (CFStringRef) 0x1;
	expect("the PostScript name of an invalid font", ATSFontGetPostScriptName(kATSFontRefUnspecified, kATSOptionFlagsDefault, &name) == kATSInvalidFontAccess);
	expect("a NULL name pointer", ATSFontGetPostScriptName(ids[0], kATSOptionFlagsDefault, NULL) == paramErr);

	// Tables: a font with a 'head' table, by the documented two calls
	ATSFontRef withHead = kATSFontRefUnspecified;
	ByteCount headSize = 0;
	for (ItemCount i = 0; i < count && withHead == kATSFontRefUnspecified; i++) {
		if (ATSFontGetTable(ids[i], 'head', 0, 0, NULL, &headSize) == noErr && headSize >= 54)
			withHead = ids[i];
	}
	expect("a font with a head table exists", withHead != kATSFontRefUnspecified);
	if (withHead != kATSFontRefUnspecified) {
		unsigned char* table = malloc(headSize);
		ByteCount size = 0;
		expect("the table", ATSFontGetTable(withHead, 'head', 0, headSize, table, &size) == noErr && size == headSize);
		// The head table has the magic number 0x5F0F3CF5 at offset 12, in big endian.
		expect("the table is big endian", table[12] == 0x5F && table[13] == 0x0F && table[14] == 0x3C && table[15] == 0xF5);

		unsigned char part[4];
		size = 0;
		expect("the table from an offset", ATSFontGetTable(withHead, 'head', 12, sizeof part, part, &size) == noErr && size == sizeof part && memcmp(part, table + 12, sizeof part) == 0);
		size = 0;
		expect("a buffer smaller than the table gets what fits", ATSFontGetTable(withHead, 'head', 0, 8, part, &size) == noErr && size == 8);
		size = 0;
		expect("the size from an offset", ATSFontGetTable(withHead, 'head', 12, 0, NULL, &size) == noErr && size == headSize - 12);
		expect("a NULL size pointer", ATSFontGetTable(withHead, 'head', 0, headSize, table, NULL) == noErr);
		expect("an offset past the end of the table", ATSFontGetTable(withHead, 'head', headSize + 1, 0, NULL, &size) == paramErr);
		expect("a table the font does not have", ATSFontGetTable(withHead, 'zzzz', 0, 0, NULL, &size) == kATSInvalidFontTableAccess);
		free(table);
	}
	ByteCount size = 0;
	expect("a table of an invalid font", ATSFontGetTable(kATSFontRefUnspecified, 'head', 0, 0, NULL, &size) == kATSInvalidFontAccess);

	// The generation count of the font database does not change while the fonts do not
	ATSGeneration generation = ATSGetGeneration();
	expect("the generation count is stable", ATSGetGeneration() == generation);

	// Notifications
	ATSFontNotificationRef subscription = NULL;
	expect("a NULL callback", ATSFontNotificationSubscribe(NULL, kATSFontNotifyOptionDefault, NULL, &subscription) == paramErr);
	expect("subscribing", ATSFontNotificationSubscribe(callback, kATSFontNotifyOptionDefault, NULL, &subscription) == noErr && subscription != NULL);
	expect("subscribing without a reference to keep", ATSFontNotificationSubscribe(callback, kATSFontNotifyOptionReceiveWhileSuspended, NULL, NULL) == noErr);
	expect("unsubscribing", ATSFontNotificationUnsubscribe(subscription) == noErr);
	expect("unsubscribing twice", ATSFontNotificationUnsubscribe(subscription) == paramErr);
	expect("unsubscribing from NULL", ATSFontNotificationUnsubscribe(NULL) == paramErr);

	free(ids);
	if (failures == 0)
		puts("PASS");
	return failures ? 1 : 0;
}
