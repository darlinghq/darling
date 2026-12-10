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

#include <CarbonCore/StringCompare.h>
#include <CarbonCore/MacErrors.h>
#include "TextUtilsInternal.h"
#include <string.h>
#include <CarbonCore/Script.h>

#if !__LP64__
static short sign(long v)
{
	return v < 0 ? -1 : (v > 0 ? 1 : 0);
}

// QUIRK: the order of two scripts or two languages is the order of their codes (script 0 before script 1,
// language 0 before language 11), -1 for first before second. Not documented. Evidence: black-box
// observation on macOS 10.14.4 i386 (tier 2), vd-upstream/mac-probes/rl1202-script-probe.c.
// Test: tests/src/text_utilities.c (text_utilities_quirk_script_order_is_code_order)
short ScriptOrder(ScriptCode script1, ScriptCode script2)
{
	return sign((long) script1 - (long) script2);
}

short LanguageOrder(LangCode language1, LangCode language2)
{
	return sign((long) language1 - (long) language2);
}

// Same length and, per byte, equal; case and diacritical marks count only if asked for.
Boolean EqualString(ConstStr255Param str1, ConstStr255Param str2, Boolean caseSensitive, Boolean diacSensitive)
{
	if (str1[0] != str2[0])
		return false;
	for (int i = 1; i <= str1[0]; i++)
	{
		unsigned char a = str1[i], b = str2[i];
		if (a == b)
			continue;
		if (!diacSensitive)
		{
			a = macRomanStripDiacritic(a);
			b = macRomanStripDiacritic(b);
		}
		if (!caseSensitive)
		{
			a = macRomanUpper(a);
			b = macRomanUpper(b);
		}
		if (a != b)
			return false;
	}
	return true;
}

// The place of a character in the order of the Macintosh file system (Inside Macintosh: Text, Table 5-2): its code after the diacritical
// mark is removed (unless diacritical marks count) and a lower case letter is made upper case (unless case counts); the ligatures
// fall between their first letter and the next one (AE after A, OE after O, the sharp s after S).
static int fileSystemOrder(unsigned char c, bool caseSensitive, bool diacSensitive)
{
	unsigned char letter;
	switch (c)
	{
		case 0xAE: case 0xBE: letter = c == 0xAE ? 'A' : 'a'; break;   // AE, ae
		case 0xCE: case 0xCF: letter = c == 0xCE ? 'O' : 'o'; break;   // OE, oe
		case 0xA7: letter = 's'; break;                                // the sharp s
		default: return macRomanFileSystemFold(c, !diacSensitive, !caseSensitive) * 2;
	}
	return macRomanFileSystemFold(letter, false, !caseSensitive) * 2 + 1;
}

// Compares the characters in turn by their place in the file system's order, then the lengths (the shorter string first).
// Reference: Inside Macintosh: Text, "RelString" and Table 5-2; the order after the mapping is that of the character codes.
short RelString(ConstStr255Param str1, ConstStr255Param str2, Boolean caseSensitive, Boolean diacSensitive)
{
	int common = str1[0] < str2[0] ? str1[0] : str2[0];
	for (int i = 1; i <= common; i++)
	{
		int a = fileSystemOrder(str1[i], caseSensitive, diacSensitive), b = fileSystemOrder(str2[i], caseSensitive, diacSensitive);
		if (a != b)
			return a < b ? -1 : 1;
	}
	return str1[0] == str2[0] ? 0 : (str1[0] < str2[0] ? -1 : 1);
}

// Orders Mac Roman text: by the letters without case and marks first, then the shorter text first, then
// the text without marks, then upper case before lower case.
// QUIRK: when the texts differ only in case, the upper case one sorts first (A before a). Not
// documented. Evidence: black-box observation on macOS 10.14.4 i386 (tier 2).
// Test: tests/src/text_utilities.c (text_utilities_quirk_text_order_upper_case_first)
short TextOrder(const void* aPtr, const void* bPtr, short aLen, short bLen, ScriptCode aScript, ScriptCode bScript, LangCode aLang, LangCode bLang)
{
	if (aScript != bScript)
		return ScriptOrder(aScript, bScript);
	if (aLang != bLang && aScript != 0)
		return LanguageOrder(aLang, bLang);

	const unsigned char* a = (const unsigned char*) aPtr;
	const unsigned char* b = (const unsigned char*) bPtr;
	long alen = aLen < 0 ? 0 : aLen, blen = bLen < 0 ? 0 : bLen;
	long common = alen < blen ? alen : blen;

	for (long i = 0; i < common; i++)
	{
		unsigned char x = macRomanUpper(macRomanStripDiacritic(a[i]));
		unsigned char y = macRomanUpper(macRomanStripDiacritic(b[i]));
		if (x != y)
			return x < y ? -1 : 1;
	}
	if (alen != blen)
		return alen < blen ? -1 : 1;
	for (long i = 0; i < common; i++)
	{
		unsigned char x = macRomanStripDiacritic(a[i]), y = macRomanStripDiacritic(b[i]);
		bool xm = x != a[i], ym = y != b[i];
		if (xm != ym)
			return xm ? 1 : -1;
	}
	for (long i = 0; i < common; i++)
	{
		unsigned char x = macRomanStripDiacritic(a[i]), y = macRomanStripDiacritic(b[i]);
		if (x != y)
			return macRomanUpper(x) == x ? -1 : 1; // the upper case one first
	}
	for (long i = 0; i < common; i++)
		if (a[i] != b[i])
			return a[i] < b[i] ? -1 : 1;
	return 0;
}
#endif

// The order of two Mac Roman strings for RelString and relstring, -1, 0 or 1. The levels are the same as those of
// TextOrder, each tried only if everything before it is equal: the letters without case and marks, then the shorter
// text first; with diacSensitive the text without marks before the text with them, and a different mark by its upper
// case form; with caseSensitive the upper case letter before the lower case one.
// QUIRK: the marks are ordered by the Mac Roman code of the upper case form of the character, so an e with an acute
// accent sorts before an e with a grave accent. Not documented. Evidence: black-box observation of RelString and
// relstring on macOS 10.14.4 and 26.7.3, x86_64 (tier 2), vd-upstream/mac-probes/host5-relstring-probe.c.
// Test: tests/src/carboncore_string_compare.c (carboncore_string_compare_quirk_marks_in_code_order)
static short romanOrder(const unsigned char* a, long alen, const unsigned char* b, long blen, bool caseSensitive, bool diacSensitive)
{
	long common = alen < blen ? alen : blen;

	for (long i = 0; i < common; i++)
	{
		unsigned char x = macRomanUpper(macRomanStripDiacritic(a[i]));
		unsigned char y = macRomanUpper(macRomanStripDiacritic(b[i]));
		if (x != y)
			return x < y ? -1 : 1;
	}
	if (alen != blen)
		return alen < blen ? -1 : 1;

	if (diacSensitive)
	{
		for (long i = 0; i < common; i++)
		{
			bool am = macRomanStripDiacritic(a[i]) != a[i], bm = macRomanStripDiacritic(b[i]) != b[i];
			if (am != bm)
				return am ? 1 : -1;
		}
		for (long i = 0; i < common; i++)
		{
			unsigned char x = macRomanUpper(a[i]), y = macRomanUpper(b[i]);
			if (x != y)
				return x < y ? -1 : 1;
		}
	}
	if (caseSensitive)
	{
		for (long i = 0; i < common; i++)
		{
			unsigned char x = macRomanStripDiacritic(a[i]), y = macRomanStripDiacritic(b[i]);
			if (x != y)
				return macRomanUpper(x) == x ? -1 : 1; // the upper case one first
		}
	}
	return 0;
}

short RelString(ConstStr255Param str1, ConstStr255Param str2, Boolean caseSensitive, Boolean diacSensitive)
{
	return romanOrder(str1 + 1, str1[0], str2 + 1, str2[0], caseSensitive, diacSensitive);
}

// RelString for C strings; a null pointer is the empty string
short relstring(const char* str1, const char* str2, Boolean caseSensitive, Boolean diacSensitive)
{
	if (!str1)
		str1 = "";
	if (!str2)
		str2 = "";
	return romanOrder((const unsigned char*) str1, (long) strlen(str1), (const unsigned char*) str2, (long) strlen(str2), caseSensitive, diacSensitive);
}
