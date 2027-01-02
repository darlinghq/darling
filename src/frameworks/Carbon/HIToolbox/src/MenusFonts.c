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

// The Menu Manager calls that fill a menu from resources and from the font families (32-bit only, as on
// macOS): InsertResMenu, AppendResMenu, InsertIntlResMenu, InsertFontResMenu and the standard font menu
// (CreateStandardFontMenu, UpdateStandardFontMenu, GetFontFamilyFromMenuSelection).
// The names of 'FOND' and 'FONT' resources are the font families of the Font Manager of QuickDraw (QD); for
// any other type the names of the resources of that type in the open resource files are listed, and the type
// 'DRVR' lists nothing. The names are put into the menu sorted, as a block after the item given.
// Reference: Menu Manager Reference (InsertResMenu, AppendResMenu, CreateStandardFontMenu).

#include <HIToolbox/Menus.h>

#if !__LP64__

#include <CarbonCore/MacErrors.h>
#include <CarbonCore/Resources.h>
#include <CoreText/CoreText.h>
#include <QD/QD.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include "MenusInternal.h"

enum {
	kScriptAll = -3,   // smAllScripts
	kFirstScriptFOND = 16384,
	kScriptFONDRange = 512,
	kFontPropertyCreator = 'dlng',
	kFontPropertyTag = 'ffam',
};

struct Entry
{
	unsigned char name[256];
	short script;
	short family;   // for fonts
};

struct FontProperty
{
	SInt16 family;
	SInt16 style;
	SInt16 hierID;       // the submenu of the item, 0 for none
	SInt16 firstHierID;  // of the standard font menu the item belongs to
	UInt32 options;
};

// ---------------------------------------------------------------------------------------
// The order of the names
// ---------------------------------------------------------------------------------------

// The weight of a byte of a Mac OS Roman name: a letter weighs the same with and without an accent, upper case
// letters before lower case ones; other characters keep their order, with the symbols that come after the
// letters in the order of the text ([ \ ] ^ _ ` { | } ~ and the Mac OS Roman symbols) after all of them.
static unsigned char g_base[256];      // the ASCII letter an accented one is made of, or 0
static pthread_once_t g_baseOnce = PTHREAD_ONCE_INIT;

static void initBase(void)
{
	for (int c = 0x80; c < 0x100; c++)
	{
		unsigned char byte = (unsigned char) c;
		CFStringRef s = CFStringCreateWithBytes(NULL, &byte, 1, kCFStringEncodingMacRoman, false);

		if (!s)
			continue;
		CFMutableStringRef d = CFStringCreateMutableCopy(NULL, 0, s);

		CFStringNormalize(d, kCFStringNormalizationFormD);
		if (CFStringGetLength(d) > 1)
		{
			UniChar u = CFStringGetCharacterAtIndex(d, 0);

			if ((u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z'))
				g_base[c] = (unsigned char) u;
		}
		CFRelease(d);
		CFRelease(s);
	}
}

static unsigned weightOf(unsigned char c, int* secondary)
{
	*secondary = 0;
	if (c >= 0x80 && g_base[c])
	{
		*secondary = 1;
		c = g_base[c];
	}
	if (c >= 'a' && c <= 'z')
		return 0x100 + (unsigned) (c - 'a') * 2 + 1;
	if (c >= 'A' && c <= 'Z')
		return 0x100 + (unsigned) (c - 'A') * 2;
	if (c < 0x5B)
		return c;
	return 0x1000 + c;
}

// QUIRK: the names put into a menu by the resource menu calls are ordered per character: space and punctuation
// first, then digits, then : ; < = > ? @, then the letters (a capital before the small letter of the same letter,
// so "Ab" comes before "a"), then [ \ ] ^ _ ` { | } ~ and the Mac OS Roman symbols. Not documented. Evidence:
// black-box observation on macOS 10.14.4 i386 (tier 2): the names of one-character-plus-z resources, probe
// mac-probes/rl1207-host6/menu-resmenu-font/rm4.c. The place of accented letters is approximated (they weigh as
// their base letter, an accented one after the plain one when nothing else differs); macOS differs for some.
// Test: test_quirk_name_order in tests/src/carbon_menu_resmenu.c
static int compareNames(const unsigned char* a, const unsigned char* b)
{
	size_t la = a[0], lb = b[0];
	int tieBreak = 0;

	pthread_once(&g_baseOnce, initBase);
	for (size_t i = 1; i <= la && i <= lb; i++)
	{
		int sa, sb;
		unsigned wa = weightOf(a[i], &sa), wb = weightOf(b[i], &sb);

		if (wa != wb)
			return wa < wb ? -1 : 1;
		if (!tieBreak && (sa != sb))
			tieBreak = sa < sb ? -1 : 1;
	}
	if (la != lb)
		return la < lb ? -1 : 1;
	if (tieBreak)
		return tieBreak;
	return memcmp(a + 1, b + 1, la);
}

// The order the scripts come in when all of them are listed
static int scriptRank(short script)
{
	static const short order[] = { 0, 29, 7, 2, 25, 1, 3 };

	for (int i = 0; i < 7; i++)
		if (order[i] == script)
			return i;
	return 100 + script;
}

static int compareEntries(const void* x, const void* y)
{
	const struct Entry* a = x;
	const struct Entry* b = y;
	int ra = scriptRank(a->script), rb = scriptRank(b->script);

	if (ra != rb)
		return ra < rb ? -1 : 1;
	return compareNames(a->name, b->name);
}

// ---------------------------------------------------------------------------------------
// Putting names into a menu
// ---------------------------------------------------------------------------------------

static MenuItemIndex clampAfter(MenuRef menu, MenuItemIndex after)
{
	// a negative index (as a 16-bit signed number) puts the names at the start
	SInt16 signedAfter = (SInt16) after;

	if (signedAfter < 0)
		return 0;
	ItemCount count = CountMenuItems(menu);
	return after > count ? (MenuItemIndex) count : after;
}

static CFStringRef copyText(const unsigned char* bytes, short script)
{
	CFStringRef s = NULL;

	if (script != 0)
		s = CFStringCreateWithBytes(NULL, bytes + 1, bytes[0], (CFStringEncoding) script, false);
	if (!s)
		s = CFStringCreateWithBytes(NULL, bytes + 1, bytes[0], kCFStringEncodingMacRoman, false);
	return s;
}

static void putEntries(MenuRef menu, MenuItemIndex after, struct Entry* entries, size_t count, bool setEncoding)
{
	qsort(entries, count, sizeof(*entries), compareEntries);
	for (size_t i = 0; i < count; i++)
	{
		if (i > 0 && entries[i].script == entries[i - 1].script && memcmp(entries[i].name, entries[i - 1].name, entries[i].name[0] + 1) == 0 && entries[i].family == entries[i - 1].family)
			continue;
		CFStringRef text = copyText(entries[i].name, entries[i].script);

		if (!text)
			continue;
		bool separator = entries[i].name[0] == 1 && entries[i].name[1] == '-';

		if (InsertMenuItemTextWithCFString(menu, text, after, separator ? kMenuItemAttrSeparator : 0, 0) == noErr)
		{
			after++;
			if (setEncoding)
				SetMenuItemTextEncoding(menu, after, (TextEncoding) entries[i].script);
		}
		CFRelease(text);
	}
}

// The script of a resource number: the numbers below 16384 are Roman, then 512 numbers for each script
static short scriptOfID(ResID id)
{
	if (id < kFirstScriptFOND)
		return 0;
	return (short) (1 + (id - kFirstScriptFOND) / kScriptFONDRange);
}

// QUIRK: the script filter -3 (all scripts) lists everything, -1 and -2 (the system and the current script) list the
// Roman script, and every other negative filter lists nothing. Documented only for the script codes. Evidence:
// black-box observation on macOS 10.14.4 i386 (tier 2), probe mac-probes/rl1207-host6/menu-resmenu-font/rm8.c.
// Test: test_quirk_negative_script_filters in tests/src/carbon_menu_resmenu.c
static bool scriptWanted(short filter, short script)
{
	if (filter == kScriptAll)
		return true;
	if (filter == -1 || filter == -2)
		filter = 0;
	return filter == script;
}

// The font families of the Font Manager that have the script, with their names
static size_t collectFamilies(short filter, struct Entry** out)
{
	FMFontFamilyIterator it;
	size_t capacity = 64, count = 0;
	struct Entry* entries = malloc(capacity * sizeof(*entries));
	FMFontFamily family;

	*out = entries;
	if (!entries || FMCreateFontFamilyIterator(NULL, NULL, 0, &it) != noErr)
		return 0;
	while (FMGetNextFontFamily(&it, &family) == noErr)
	{
		struct Entry entry;
		UInt32 encoding = 0;

		memset(&entry, 0, sizeof(entry));
		if (FMGetFontFamilyName(family, entry.name) != noErr || entry.name[0] == 0 || entry.name[1] == '.' || entry.name[1] == '%')
			continue;
		if (FMGetFontFamilyTextEncoding(family, &encoding) == noErr)
			entry.script = (short) ((encoding & 0xFFFF) < 32 ? (encoding & 0xFFFF) : 0);
		entry.family = family;
		if (!scriptWanted(filter, entry.script))
			continue;
		if (count == capacity)
		{
			capacity *= 2;
			struct Entry* bigger = realloc(entries, capacity * sizeof(*entries));

			if (!bigger)
				break;
			entries = bigger;
			*out = entries;
		}
		entries[count++] = entry;
	}
	FMDisposeFontFamilyIterator(&it);
	return count;
}

static void insertFonts(MenuRef menu, MenuItemIndex after, short filter)
{
	struct Entry* entries = NULL;
	size_t count = collectFamilies(filter, &entries);

	putEntries(menu, after, entries, count, true);
	free(entries);
}

static void insertResourceNames(MenuRef menu, ResType type, MenuItemIndex after, short filter)
{
	if (type == 'DRVR')
		return;
	if (type == 'FOND' || type == 'FONT')
	{
		insertFonts(menu, after, filter);
		return;
	}

	ResourceCount total = CountResources(type);
	struct Entry* entries = malloc((total ? total : 1) * sizeof(*entries));
	size_t count = 0;

	if (!entries)
		return;
	SetResLoad(false);
	for (ResourceIndex i = 1; i <= total; i++)
	{
		Handle resource = GetIndResource(type, i);
		ResID id;
		ResType resourceType;
		Str255 name;

		if (!resource)
			continue;
		GetResInfo(resource, &id, &resourceType, name);
		// unnamed resources, and names that start with a period or a percent sign, are not listed
		if (name[0] == 0 || name[1] == '.' || name[1] == '%')
			continue;
		memset(&entries[count], 0, sizeof(entries[count]));
		memcpy(entries[count].name, name, name[0] + 1);
		entries[count].script = scriptOfID(id);
		if (scriptWanted(filter, entries[count].script))
			count++;
	}
	SetResLoad(true);
	putEntries(menu, after, entries, count, true);
	free(entries);
}

void InsertResMenu(MenuRef theMenu, ResType theType, MenuItemIndex afterItem)
{
	if (_HIIsMenu(theMenu))
		insertResourceNames(theMenu, theType, clampAfter(theMenu, afterItem), kScriptAll);
}

void AppendResMenu(MenuRef theMenu, ResType theType)
{
	if (_HIIsMenu(theMenu))
		insertResourceNames(theMenu, theType, (MenuItemIndex) CountMenuItems(theMenu), kScriptAll);
}

void InsertIntlResMenu(MenuRef theMenu, ResType theType, MenuItemIndex afterItem, short scriptFilter)
{
	if (_HIIsMenu(theMenu))
		insertResourceNames(theMenu, theType, clampAfter(theMenu, afterItem), scriptFilter);
}

void InsertFontResMenu(MenuRef theMenu, MenuItemIndex afterItem, short scriptFilter)
{
	if (_HIIsMenu(theMenu))
		insertFonts(theMenu, clampAfter(theMenu, afterItem), scriptFilter);
}

// ---------------------------------------------------------------------------------------
// The standard font menu
// ---------------------------------------------------------------------------------------

struct Face
{
	CFStringRef style;
	SInt16 bits;   // QuickDraw style: 1 bold, 2 italic
};

static int compareFaces(const void* x, const void* y)
{
	return (int) CFStringCompare(((const struct Face*) x)->style, ((const struct Face*) y)->style, kCFCompareNonliteral);
}

// The faces of a family, as submenu entries; the caller releases the styles
static size_t copyFaces(CFStringRef family, struct Face** out)
{
	CFStringRef keys[1] = { kCTFontFamilyNameAttribute };
	CFTypeRef values[1] = { family };
	CFDictionaryRef attributes = CFDictionaryCreate(NULL, (const void**) keys, (const void**) values, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CTFontDescriptorRef descriptor = CTFontDescriptorCreateWithAttributes(attributes);
	CFArrayRef matches = CTFontDescriptorCreateMatchingFontDescriptors(descriptor, NULL);
	CFIndex n = matches ? CFArrayGetCount(matches) : 0;
	struct Face* faces = calloc(n ? n : 1, sizeof(*faces));
	size_t count = 0;

	for (CFIndex i = 0; i < n; i++)
	{
		CTFontDescriptorRef face = CFArrayGetValueAtIndex(matches, i);
		CFStringRef style = CTFontDescriptorCopyAttribute(face, kCTFontStyleNameAttribute);
		CFDictionaryRef traits = CTFontDescriptorCopyAttribute(face, kCTFontTraitsAttribute);
		SInt16 bits = 0;

		if (traits)
		{
			CFNumberRef symbolic = CFDictionaryGetValue(traits, kCTFontSymbolicTrait);
			SInt32 value = 0;

			if (symbolic && CFNumberGetValue(symbolic, kCFNumberSInt32Type, &value))
			{
				if (value & kCTFontBoldTrait)
					bits |= 1;
				if (value & kCTFontItalicTrait)
					bits |= 2;
			}
			CFRelease(traits);
		}
		if (!style)
			continue;
		bool seen = false;

		for (size_t j = 0; j < count; j++)
			if (CFEqual(faces[j].style, style) && faces[j].bits == bits)
				seen = true;
		if (seen)
		{
			CFRelease(style);
			continue;
		}
		faces[count].style = style;
		faces[count].bits = bits;
		count++;
	}
	qsort(faces, count, sizeof(*faces), compareFaces);
	if (matches)
		CFRelease(matches);
	CFRelease(descriptor);
	CFRelease(attributes);
	*out = faces;
	return count;
}

static void markItem(MenuRef menu, MenuItemIndex item, SInt16 family, SInt16 style, SInt16 hierID, SInt16 firstHierID, UInt32 options)
{
	struct FontProperty property = { family, style, hierID, firstHierID, options };

	SetMenuItemProperty(menu, item, kFontPropertyCreator, kFontPropertyTag, sizeof(property), &property);
}

static bool getMark(MenuRef menu, MenuItemIndex item, struct FontProperty* property)
{
	ByteCount actual = 0;

	return GetMenuItemProperty(menu, item, kFontPropertyCreator, kFontPropertyTag, sizeof(*property), &actual, property) == noErr && actual == sizeof(*property);
}

static OSStatus fillFontMenu(MenuRef menu, MenuItemIndex after, MenuID firstHierMenuID, OptionBits options, ItemCount* outHierMenuCount)
{
	struct Entry* entries = NULL;
	size_t count = collectFamilies(kScriptAll, &entries);
	ItemCount hierCount = 0;
	bool hierarchical = (options & kHierarchicalFontMenuOption) != 0;

	qsort(entries, count, sizeof(*entries), compareEntries);
	for (size_t i = 0; i < count; i++)
	{
		CFStringRef text = copyText(entries[i].name, entries[i].script);

		if (!text)
			continue;
		if (InsertMenuItemTextWithCFString(menu, text, after, 0, 0) != noErr)
		{
			CFRelease(text);
			continue;
		}
		after++;
		if (!hierarchical)
			SetMenuItemTextEncoding(menu, after, (TextEncoding) entries[i].script);
		SInt16 hierID = 0;

		if (hierarchical)
		{
			struct Face* faces = NULL;
			size_t faceCount = copyFaces(text, &faces);

			// a family with one face has no submenu
			if (faceCount > 1)
			{
				MenuRef sub = NULL;

				hierID = (SInt16) (firstHierMenuID + hierCount);
				if (CreateNewMenu(hierID, 0, &sub) == noErr)
				{
					for (size_t f = 0; f < faceCount; f++)
					{
						MenuItemIndex idx = 0;

						AppendMenuItemTextWithCFString(sub, faces[f].style, 0, 0, &idx);
						markItem(sub, idx, entries[i].family, faces[f].bits, 0, firstHierMenuID, options);
					}
					InsertMenu(sub, kInsertHierarchicalMenu);
					CFRelease((CFTypeRef) sub);
					SetMenuItemHierarchicalID(menu, after, hierID);
					hierCount++;
				}
				else
					hierID = 0;
			}
			for (size_t f = 0; f < faceCount; f++)
				CFRelease(faces[f].style);
			free(faces);
		}
		markItem(menu, after, entries[i].family, 0, hierID, (SInt16) firstHierMenuID, options);
		CFRelease(text);
	}
	free(entries);
	if (outHierMenuCount)
		*outHierMenuCount = hierCount;
	return noErr;
}

OSStatus CreateStandardFontMenu(MenuRef menu, MenuItemIndex afterItem, MenuID firstHierMenuID, OptionBits options, ItemCount* outHierMenuCount)
{
	if (!_HIIsMenu(menu))
		return menuInvalidErr;
	// QUIRK: afterItem has no effect, the families are always added at the end of the menu. Not documented (the
	// header says the families follow the item). Evidence: black-box observation on macOS 10.14.4 i386 (tier 2):
	// afterItem 0, 1, 2, 3, 100 and -1 gave the same menu, probe mac-probes/rl1207-host6/menu-resmenu-font/rm9.c.
	// Test: test_quirk_standard_font_menu_appends in tests/src/carbon_menu_resmenu.c
	(void) afterItem;
	return fillFontMenu(menu, (MenuItemIndex) CountMenuItems(menu), firstHierMenuID, options, outHierMenuCount);
}

OSStatus UpdateStandardFontMenu(MenuRef menu, ItemCount* outHierMenuCount)
{
	if (!_HIIsMenu(menu))
		return menuInvalidErr;

	// the items made by CreateStandardFontMenu carry the family; the first one tells where the block starts
	// and what it was made with
	ItemCount count = CountMenuItems(menu);
	MenuItemIndex first = 0;
	struct FontProperty firstProperty;

	for (MenuItemIndex i = 1; i <= count; i++)
	{
		struct FontProperty p;

		if (getMark(menu, i, &p))
		{
			if (!first)
			{
				first = i;
				firstProperty = p;
			}
		}
	}
	if (!first)
	{
		if (outHierMenuCount)
			*outHierMenuCount = 0;
		return menuPropertyNotFoundErr;
	}
	for (MenuItemIndex i = (MenuItemIndex) count; i >= 1; i--)
	{
		struct FontProperty p;

		if (getMark(menu, i, &p))
		{
			if (p.hierID)
				DeleteMenu(p.hierID);
			DeleteMenuItem(menu, i);
		}
	}
	return fillFontMenu(menu, (MenuItemIndex) (first - 1), firstProperty.firstHierID, firstProperty.options, outHierMenuCount);
}

OSStatus GetFontFamilyFromMenuSelection(MenuRef menu, MenuItemIndex item, FMFontFamily* outFontFamily, FMFontStyle* outStyle)
{
	if (!_HIIsMenu(menu))
		return menuInvalidErr;
	if (!outFontFamily || !outStyle || item > CountMenuItems(menu))
		return paramErr;

	struct FontProperty property;

	if (item == 0 || !getMark(menu, item, &property))
	{
		// an item that is no font: no family
		*outFontFamily = -1;
		*outStyle = 0;
		return noErr;
	}
	*outFontFamily = property.family;
	*outStyle = property.style;
	return noErr;
}

#endif
