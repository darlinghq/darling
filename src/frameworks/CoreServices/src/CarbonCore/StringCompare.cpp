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

// The headers hide from 64-bit programs much of what is implemented here and exported to them as well
#define CARBONCORE_IMPLEMENTATION

#include <CarbonCore/StringCompare.h>
#include <CarbonCore/MacErrors.h>
#include "TextUtilsInternal.h"
#include "StringCompareRank.h"
#include <string.h>
#include <CarbonCore/Script.h>

// In the 64-bit CarbonCore as well, although the header of Apple hides it there
static short sign(long v)
{
	return v < 0 ? -1 : (v > 0 ? 1 : 0);
}

// QUIRK: the order of two scripts or two languages is the order of their codes (script 0 before script 1,
// language 0 before language 11), -1 for first before second. Not documented. Evidence: black-box
// observation on macOS 10.14.4 i386 (tier 2), vd-upstream/mac-probes/rl1202-script-probe.c.
// Test: tests/src/text_utilities.c (text_utilities_quirk_script_order_is_code_order)
extern "C" short ScriptOrder(ScriptCode script1, ScriptCode script2)
{
	return sign((long) script1 - (long) script2);
}

// The order of two different bytes that the earlier levels found equal (so they are two forms of one letter): the upper
// case form first, and between two lower case forms (the i and the dotless i of Mac Roman, both with the upper case I) the
// lower code first. Antisymmetric, unlike "the one that is upper case first", which gave 1 for both orders of two lower case forms.
// Used by TextOrder only (RelString has the rank tables). Evidence: none for TextOrder on 26.1 beyond antisymmetry.
static short caseOrder(unsigned char x, unsigned char y)
{
	bool xUpper = macRomanUpper(x) == x, yUpper = macRomanUpper(y) == y;
	if (xUpper != yUpper)
		return xUpper ? -1 : 1;
	return x < y ? -1 : 1;
}

short LanguageOrder(LangCode language1, LangCode language2)
{
	return sign((long) language1 - (long) language2);
}

// Same length and, per byte, of equal rank (the rank tables of RelString: case and diacritical marks count only if asked for).
Boolean EqualString(ConstStr255Param str1, ConstStr255Param str2, Boolean caseSensitive, Boolean diacSensitive)
{
	const unsigned char* rank = kRelStringRank[(caseSensitive ? 2 : 0) + (diacSensitive ? 1 : 0)];

	if (str1[0] != str2[0])
		return false;
	for (int i = 1; i <= str1[0]; i++)
		if (rank[str1[i]] != rank[str2[i]])
			return false;
	return true;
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
			return caseOrder(x, y);
	}
	for (long i = 0; i < common; i++)
		if (a[i] != b[i])
			return a[i] < b[i] ? -1 : 1;
	return 0;
}

short CompareText(const void* aPtr, const void* bPtr, short aLen, short bLen, Handle itl2Handle)
{
	(void) itl2Handle;
	return TextOrder(aPtr ? aPtr : "", bPtr ? bPtr : "", aPtr ? aLen : 0, bPtr ? bLen : 0, smSystemScript, smSystemScript,
		0, 0);
}

short CompareString(ConstStr255Param aStr, ConstStr255Param bStr, Handle itl2Handle)
{
	static const unsigned char empty[1] = { 0 };

	if (!aStr)
		aStr = empty;
	if (!bStr)
		bStr = empty;
	return CompareText(aStr + 1, bStr + 1, aStr[0], bStr[0], itl2Handle);
}

#if !__LP64__
short MacCompareString(ConstStr255Param aStr, ConstStr255Param bStr, Handle itl2Handle)
{
	return CompareString(aStr, bStr, itl2Handle);
}
#endif

// Inside Macintosh: Text, Text Utilities, "Comparing Strings"
short StringOrder(ConstStr255Param aStr, ConstStr255Param bStr, ScriptCode aScript, ScriptCode bScript, LangCode aLang, LangCode bLang)
{
	static const unsigned char empty[1] = { 0 };

	if (!aStr)
		aStr = empty;
	if (!bStr)
		bStr = empty;
	return TextOrder(aStr + 1, bStr + 1, aStr[0], bStr[0], aScript, bScript, aLang, bLang);
}

short IdenticalString(ConstStr255Param aStr, ConstStr255Param bStr, Handle itl2Handle)
{
	return CompareString(aStr, bStr, itl2Handle) != 0;
}

// The order of two Mac Roman strings for RelString and relstring, -1, 0 or 1: the first byte that differs in rank decides,
// else the shorter text is first. The rank tables (one per combination of the flags) are the order macOS 26.1 gives
// every pair of one-byte strings, so that these are exact.
// The bytes are ranked from the left, the shorter text first when one is a prefix of the other. Evidence: black-box
// observation of RelString and EqualString on macOS 26.1 (arm64, tier 2) on pairs such as ("aa", "Ab"), where a comparison
// by levels (letters first, then case) gives the other answer: tests/m68k-classic/check_relstring.cpp; the cases of
// tests/src/carboncore_string_compare.c (macOS 10.14.4 and 26.7.3) agree.
// Evidence for the ranks: black-box observation of RelString and EqualString on macOS 26.1, arm64 and x86_64 (tier 2),
// tests/m68k-classic/relstring-macos26.txt, tools/relstring-ranks/gen.py. They are not the order of the code of the upper
// case letter without marks: 0xCA (no-break space) equals the space, and with caseSensitive every A sorts before AE,
// which sorts before a; the marked A equal A without diacSensitive and follow it with diacSensitive.
// Test: tests/m68k-classic/check_relstring.cpp (all 4 x 65536 pairs), tests/src/carboncore_string_compare.c
static short romanOrder(const unsigned char* a, long alen, const unsigned char* b, long blen, bool caseSensitive, bool diacSensitive)
{
	const unsigned char* rank = kRelStringRank[(caseSensitive ? 2 : 0) + (diacSensitive ? 1 : 0)];
	long common = alen < blen ? alen : blen;

	for (long i = 0; i < common; i++)
		if (rank[a[i]] != rank[b[i]])
			return rank[a[i]] < rank[b[i]] ? -1 : 1;
	if (alen != blen)
		return alen < blen ? -1 : 1;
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
