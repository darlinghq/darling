/*
This file is part of Darling.

Copyright (C) 2017 Lubos Dolezel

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

#include <CarbonCore/TextUtils.h>
#include <CarbonCore/NumberFormatting.h>
#include <CarbonCore/Resources.h>
#include <CarbonCore/MacMemory.h>
#include <CarbonCore/MacRecordHeap.h>
#include <CarbonCore/MacErrors.h>
#include <CarbonCore/Script.h>
#include <CoreFoundation/CoreFoundation.h>
#include <mutex>
#include "TextUtilsInternal.h"
#include <stdint.h>
#include <cstring>
#include <cstdlib>
#include <algorithm>

// The Mac Roman forms of the bytes 0x80...0xFF without a diacritical mark and in upper case, from the
// Unicode decomposition and case mapping of what the byte stands for.
static unsigned char g_stripTable[256], g_upperTable[256], g_lowerTable[256];
static std::once_flag g_tablesOnce;

static void buildTables()
{
	for (int b = 0; b < 256; b++)
	{
		g_stripTable[b] = (unsigned char) b;
		g_upperTable[b] = (unsigned char) ((b >= 'a' && b <= 'z') ? b - 32 : b);
		g_lowerTable[b] = (unsigned char) ((b >= 'A' && b <= 'Z') ? b + 32 : b);
	}
	for (int b = 0x80; b < 256; b++)
	{
		UInt8 byte = (UInt8) b;
		CFStringRef s = CFStringCreateWithBytes(nullptr, &byte, 1, kCFStringEncodingMacRoman, false);
		if (!s)
			continue;

		CFMutableStringRef decomposed = CFStringCreateMutableCopy(nullptr, 0, s);
		CFStringNormalize(decomposed, kCFStringNormalizationFormD);
		if (CFStringGetLength(decomposed) > 1 && CFStringGetCharacterAtIndex(decomposed, 0) < 0x80)
			g_stripTable[b] = (unsigned char) CFStringGetCharacterAtIndex(decomposed, 0);
		CFRelease(decomposed);

		CFMutableStringRef upper = CFStringCreateMutableCopy(nullptr, 0, s);
		CFStringUppercase(upper, nullptr);
		if (CFStringGetLength(upper) == 1)
		{
			UInt8 out;
			CFIndex used = 0;
			if (CFStringGetBytes(upper, CFRangeMake(0, 1), kCFStringEncodingMacRoman, 0, false, &out, 1, &used) == 1 && used == 1)
				g_upperTable[b] = out;
		}
		CFRelease(upper);

		CFMutableStringRef lower = CFStringCreateMutableCopy(nullptr, 0, s);
		CFStringLowercase(lower, nullptr);
		if (CFStringGetLength(lower) == 1)
		{
			UInt8 out;
			CFIndex used = 0;
			if (CFStringGetBytes(lower, CFRangeMake(0, 1), kCFStringEncodingMacRoman, 0, false, &out, 1, &used) == 1 && used == 1)
				g_lowerTable[b] = out;
		}
		CFRelease(lower);
		CFRelease(s);
	}
}

unsigned char macRomanStripDiacritic(unsigned char c)
{
	std::call_once(g_tablesOnce, buildTables);
	return g_stripTable[c];
}

unsigned char macRomanUpper(unsigned char c)
{
	std::call_once(g_tablesOnce, buildTables);
	return g_upperTable[c];
}

unsigned char macRomanLower(unsigned char c)
{
	std::call_once(g_tablesOnce, buildTables);
	return g_lowerTable[c];
}

#if !__LP64__
// The 'STR ' resource with the ID (nil if there is none)
StringHandle GetString(short stringID)
{
	return (StringHandle) GetResource('STR ', stringID);
}

// An item of the 'STR#' resource with the ID: a 16 bit count followed by that many Pascal strings.
// An item that is not there gives the empty string.
void GetIndString(Str255 theString, short strListID, short itemIndex)
{
	theString[0] = 0;
	Handle list = GetResource('STR#', strListID);
	if (!list || !*list)
		return;

	long size = GetHandleSize(list);
	const unsigned char* data = (const unsigned char*) *list;
	if (size < 2)
		return;
	int count = (data[0] << 8) | data[1];
	if (itemIndex < 1 || itemIndex > count)
		return;

	long pos = 2;
	for (int i = 1; i <= count && pos < size; i++)
	{
		long len = data[pos];
		if (pos + 1 + len > size)
			return;
		if (i == itemIndex)
		{
			memcpy(theString, data + pos, len + 1);
			return;
		}
		pos += 1 + len;
	}
}

// Removes the diacritical marks from Mac Roman text in place. Other scripts are left as they are.
void StripDiacritics(Ptr textPtr, short len, ScriptCode script)
{
	if (!textPtr || script != 0)
		return;
	for (short i = 0; i < len; i++)
		textPtr[i] = (char) macRomanStripDiacritic((unsigned char) textPtr[i]);
}

void UppercaseStripDiacritics(Ptr textPtr, short len, ScriptCode script)
{
	if (!textPtr || script != 0)
		return;
	for (short i = 0; i < len; i++)
		textPtr[i] = (char) macRomanUpper(macRomanStripDiacritic((unsigned char) textPtr[i]));
}
#endif

// Mac Roman text is the text of the Roman script and of the system script. For the other scripts only the ASCII letters are
// converted: their bytes above 0x7F are lead bytes and kana, which have no case.
// Evidence: black-box observation on Mac OS X 10.14.4 (i386) (tier 2), tests/src/text_utilities_case.c
static bool textIsMacRoman(ScriptCode script)
{
	return script == 0 || script == -1; // smRoman, smSystemScript
}

#if !__LP64__
void UppercaseText(char* textPtr, short len, ScriptCode script)
{
	if (!textPtr)
		return;
	for (short i = 0; i < len; i++)
	{
		unsigned char c = (unsigned char) textPtr[i];
		textPtr[i] = (char) (textIsMacRoman(script) ? macRomanUpper(c) : (c >= 'a' && c <= 'z' ? c - 32 : c));
	}
}

void LowercaseText(char* textPtr, short len, ScriptCode script)
{
	if (!textPtr)
		return;
	for (short i = 0; i < len; i++)
	{
		unsigned char c = (unsigned char) textPtr[i];
		textPtr[i] = (char) (textIsMacRoman(script) ? macRomanLower(c) : (c >= 'A' && c <= 'Z' ? c + 32 : c));
	}
}
#endif

// 0 when the texts are the same without regard to case and diacritical marks, otherwise 1 (not an ordering). The Mac Roman
// forms are compared whatever the script of the system.
// Not documented. Evidence: black-box observation on Mac OS X 10.14.4 (i386) (tier 2): "abc" and "ABC", "a" and an a with a
// grave accent compare as identical; "ab" and "abc", "a" and "b" do not.
// Test: tests/src/text_utilities_case.c
short IdenticalText(const void* aPtr, const void* bPtr, short aLen, short bLen, Handle itl2Handle)
{
	long alen = aLen < 0 ? 0 : aLen, blen = bLen < 0 ? 0 : bLen;
	if (alen != blen)
		return 1;
	const unsigned char* a = (const unsigned char*) aPtr;
	const unsigned char* b = (const unsigned char*) bPtr;
	for (long i = 0; i < alen; i++)
	{
		if (a[i] != b[i] && macRomanUpper(macRomanStripDiacritic(a[i])) != macRomanUpper(macRomanStripDiacritic(b[i])))
			return 1;
	}
	return 0;
}

#if !__LP64__
// IUMagIDString: IdenticalText with the current international resources (0 when the strings are identical, 1 when not)
short IUMagIDString(const void* aPtr, const void* bPtr, short aLen, short bLen)
{
	return IdenticalText(aPtr, bPtr, aLen, bLen, NULL);
}
#endif
// The classes of Mac Roman bytes for word selection: letters and digits make words, a run of spaces and tabs is one word,
// and every other byte is a word of its own
enum WordClass { kWordLetter, kWordSpace, kWordOther };

static WordClass wordClass(unsigned char c)
{
	if ((c >= '0' && c <= '9') || macRomanUpper(c) != c || macRomanLower(c) != c || c == 0xA7 /* sharp s */)
		return kWordLetter;
	if (c == ' ' || c == '\t')
		return kWordSpace;
	return kWordOther;
}

// Whether a word ends between offset - 1 and offset. With lineBreaks (the line-break table, nbreaks -1) a word takes the spaces
// that follow it, as a line keeps the spaces that end it.
static bool wordBoundary(const unsigned char* text, long len, long offset, bool lineBreaks)
{
	if (offset <= 0 || offset >= len)
		return true;

	WordClass before = wordClass(text[offset - 1]), after = wordClass(text[offset]);

	if (lineBreaks)
		return before == kWordSpace && after != kWordSpace;
	if (before != after)
		return true;
	return before == kWordOther;
}

#if !__LP64__
// The word around a character: the one at offset (leadingEdge), else the one before it. A custom break table is not read: the
// default rules of the Roman script system serve every table (GUESS).
void FindWordBreaks(Ptr textPtr, short textLength, short offset, Boolean leadingEdge, BreakTablePtr breaks, OffsetTable offsets,
	ScriptCode script)
{
	(void) script;
	if (!offsets)
		return;
	memset(offsets, 0, sizeof(OffsetTable));

	const unsigned char* text = (const unsigned char*) textPtr;
	long len = textPtr && textLength > 0 ? textLength : 0;
	long at = offset < 0 ? 0 : (offset > len ? len : offset);
	bool lineBreaks = breaks == (BreakTablePtr) -1;

	// No character there: an empty word at the offset
	if ((leadingEdge && at >= len) || (!leadingEdge && at <= 0))
	{
		offsets[0].offFirst = offsets[0].offSecond = (short) at;
		return;
	}

	long ch = leadingEdge ? at : at - 1, first = ch, second = ch + 1;

	while (!wordBoundary(text, len, first, lineBreaks))
		first--;
	while (!wordBoundary(text, len, second, lineBreaks))
		second++;
	offsets[0].offFirst = (short) first;
	offsets[0].offSecond = (short) second;
}
#endif

// Finds ptr1 (len1 bytes) from offset on, or with ptr1 nil takes len1 bytes at offset (len1 < 0: up to
// the end), and replaces what was found with ptr2 (len2 bytes). Nothing is replaced if ptr2 is nil.
// Returns the offset of the end of the replacement, or the start of what was found when there is no
// replacement, or -1 when ptr1 is not found.
// QUIRK: with ptr2 nil nothing is removed (a replacement of zero length is made with a non-nil ptr2),
// and the result is the offset of the match; an offset outside the data, or a negative len1 together
// with a ptr1, gives -1. Not documented. Evidence: black-box observation on macOS 10.14.4 i386
// (tier 2), vd-upstream/mac-probes/rl1202-script-probe.c.
// Test: tests/src/text_utilities.c (text_utilities_quirk_munger_nil_replacement)
long Munger(Handle h, long offset, const void* ptr1, long len1, const void* ptr2, long len2)
{
	if (!h || !*h)
		return -1;
	long size = _RecordGetMMHandleSize(h);
	if (offset < 0 || offset > size)
		return -1;

	long start = offset, matchLen;
	if (!ptr1)
	{
		matchLen = len1 < 0 ? size - offset : len1;
		if (matchLen > size - offset)
			matchLen = size - offset;
	}
	else
	{
		if (len1 < 0)
			return -1;
		matchLen = len1;
		if (len1 > 0)
		{
			const char* base = *h;
			const void* found = memmem(base + offset, size - offset, ptr1, len1);
			if (!found)
				return -1;
			start = (const char*) found - base;
		}
	}
	if (!ptr2)
		return start;

	if (len2 < 0)
		len2 = 0;
	long newSize = size - matchLen + len2;
	if (len2 > matchLen)
	{
		if (_RecordSetMMHandleSize(h, newSize) != 0)
			return -1;
		memmove(*h + start + len2, *h + start + matchLen, size - start - matchLen);
	}
	else if (len2 < matchLen)
	{
		memmove(*h + start + len2, *h + start + matchLen, size - start - matchLen);
		_RecordSetMMHandleSize(h, newSize);
	}
	if (len2 > 0)
		memmove(*h + start, ptr2, len2);
	return start + len2;
}

#if !__LP64__
// FindWord is the older name of FindWordBreaks, for the system script
void FindWord(Ptr textPtr, short textLength, short offset, Boolean leadingEdge, BreakTablePtr breaks, OffsetTable offsets)
{
	FindWordBreaks(textPtr, textLength, offset, leadingEdge, breaks, offsets, smSystemScript);
}
#endif

#if !__LP64__
extern "C" short MacReplaceText(Handle baseText, Handle substitutionText, Str15 key)
{
	return ReplaceText(baseText, substitutionText, key);
}
#endif

// Every occurrence of key in baseText, from the start and without overlaps, becomes the text of substitutionText (Inside
// Macintosh: Text, chapter 5, ReplaceText). The result is the number of replacements, or a negative error.
short ReplaceText(Handle baseText, Handle substitutionText, Str15 key)
{
	if (!baseText || !*baseText || !substitutionText || !*substitutionText || !key)
		return paramErr;
	if (key[0] == 0)
		return 0;

	long offset = 0;
	long substituteLength = _RecordGetMMHandleSize(substitutionText);
	short count = 0;

	while (count < 0x7FFF)
	{
		long end = Munger(baseText, offset, key + 1, key[0], *substitutionText, substituteLength);

		if (end == -1)
			break;
		if (end < 0)
			return (short) end;
		offset = end;
		count++;
	}
	return count;
}

// The digits of a signed decimal number, with a minus sign for a negative one, no terminator; LONG_MIN is formatted
// through its magnitude. out has room for 3 * sizeof(long) + 1 bytes; the result is the number of bytes written.
static unsigned formatDecimal(long theNum, unsigned char* out)
{
	unsigned long magnitude = (unsigned long) theNum;
	const bool negative = theNum < 0;
	if (negative)
		magnitude = 0ul - magnitude;

	unsigned char digits[3 * sizeof(long) + 1];
	unsigned count = 0;
	do
	{
		digits[count++] = (unsigned char) ('0' + magnitude % 10);
		magnitude /= 10;
	}
	while (magnitude);

	unsigned written = 0;
	if (negative)
		out[written++] = '-';
	while (count)
		out[written++] = digits[--count];
	return written;
}

// The C string variant of NumToString: the decimal digits of the number and a terminating zero byte.
void numtostring(long theNum, char* theString)
{
	if (!theString)
		return;

	unsigned char text[3 * sizeof(long) + 1];
	unsigned count = formatDecimal(theNum, text);
	memcpy(theString, text, count);
	theString[count] = 0;
}

void NumToString(long theNum, Str255 theString)
{
	if (!theString)
		return;

	unsigned char text[3 * sizeof(long) + 1];
	unsigned count = formatDecimal(theNum, text);
	theString[0] = (unsigned char) count;
	memcpy(&theString[1], text, count);
}

// Roman rules: an optional leading sign, then each character contributes its low four bits as a
// digit, with no validation; the value wraps at the width of long.
// QUIRK: the 64-bit function accumulates in 64 bits (4294967297 stays 4294967297, 3000000000 is positive). Not documented.
// Evidence: black-box observation on macOS 10.14.4 x86_64 (tier 2).
// Test: tests/src/script_manager_64bit.c
void StringToNum(ConstStr255Param theString, long* theNum)
{
	if (!theNum)
		return;
	if (!theString)
	{
		*theNum = 0;
		return;
	}

	unsigned long value = 0;
	unsigned i = 1;
	bool negative = false;
	if (theString[0] && (theString[1] == '-' || theString[1] == '+'))
	{
		negative = theString[1] == '-';
		i = 2;
	}
	for (; i <= theString[0]; i++)
		value = value * 10ul + (theString[i] & 15u);
	if (negative)
		value = 0ul - value;

	*theNum = (long) value;
}

// A string handle is a Memory Manager handle whose data is the Pascal string itself, the length byte first, so that a program can
// resize it with SetHandleSize, edit it with Munger and free it with DisposeHandle.
StringHandle NewString(const Str255 str)
{
	if (!str)
		return nullptr;
	Handle handle = _RecordNewMMHandle((size_t) str[0] + 1);
	if (!handle)
		return nullptr;
	memcpy(*handle, str, (size_t) str[0] + 1);
	return (StringHandle) handle;
}

void SetString(StringHandle handle, const Str255 str)
{
	if (!handle || !str)
		return;
	if (_RecordSetMMHandleSize((Handle) handle, (size_t) str[0] + 1) != 0)
		return;
	memcpy(*handle, str, (size_t) str[0] + 1);
}

unsigned char macRomanFileSystemFold(unsigned char c, bool stripMarks, bool toUpper)
{
	if (c > 0xD8)
		return c;
	if (stripMarks)
		c = macRomanStripDiacritic(c);
	return toUpper ? macRomanUpper(c) : c;
}

// Converts the lower case letters of the string to upper case by the rules of the Macintosh file system, up to the code $D8; the
// diacritical marks are kept when diac is true and removed when it is false.
void UpperString(Str255 str, Boolean diac)
{
	for (int i = 0; i < str[0]; i++)
		str[i+1] = macRomanFileSystemFold(str[i+1], !diac, true);
}

void upperstring(char* str, Boolean diac)
{
	while (*str)
	{
		*str = toupper(*str);
		str++;
	}
}

// The two copies may be made in place, dst being src, as c2pstr and p2cstr do: the characters are moved, not copied over themselves
void c2pstrcpy(Str255 dst, const char* src)
{
	size_t len = std::min<size_t>(strlen(src), 255);
	memmove(&dst[1], src, len);
	dst[0] = len;
}

void p2cstrcpy(char* dst, const Str255 src)
{
	size_t len = src[0];
	memmove(dst, &src[1], len);
	dst[len] = 0;
}

void CopyPascalStringToC(const Str255 src, char* dst)
{
	p2cstrcpy(dst, src);
}

void CopyCStringToPascal(const char* src, Str255 dst)
{
	c2pstrcpy(dst, src);
}

// c2pstr and p2cstr convert in place and return their argument (Inside Macintosh: Text, "Using the Text Utilities"; Universal
// Interfaces' TextUtils.h): the characters move one byte, the buffer is the caller's, and it must have room for the extra byte of a
// 255-character string. A C string longer than 255 characters is cut to 255 (GUESS: the length byte cannot say more).
StringPtr c2pstr(char* str)
{
	size_t len = std::min<size_t>(strlen(str), 255);
	
	memmove(str+1, str, len);
	str[0] = (char) len;
	return (StringPtr) str;
}

StringPtr C2PStr(Ptr str)
{
	return c2pstr(str);
}

char* p2cstr(StringPtr str)
{
	size_t len = str[0];
	
	memmove(str, str+1, len);
	str[len] = 0;
	return (char*) str;
}

Ptr P2CStr(StringPtr str)
{
	return p2cstr(str);
}

// QUIRK: each byte of the type that is not printable ASCII (0x20...0x7f) is stored as a space,
// so the result is always four characters long.
// Not documented. Evidence: black-box observation on macOS 27.0.1, arm64 and x86_64 (tier 2),
// vd-upstream/mac-probes/v124-ostype-probe.c.
// Test: test_ostype_to_cstring in tests/src/private_spi_stubs.c
void OSTypeToCString(OSType theType, char* theString)
{
	for (int i = 0; i < 4; i++)
	{
		unsigned char byte = (theType >> (24 - 8 * i)) & 0xFF;
		theString[i] = (byte >= 0x20 && byte < 0x80) ? byte : ' ';
	}
	theString[4] = '\0';
}

// ---- Pascal string helpers (a length byte and up to 255 bytes) ----

StringPtr PLstrcpy(StringPtr str1, ConstStr255Param str2)
{
	memmove(str1, str2, (size_t) str2[0] + 1);
	return str1;
}

// The text of str2 is cut off where the result would be longer than 255 bytes.
StringPtr PLstrcat(StringPtr str1, ConstStr255Param str2)
{
	size_t room = 255 - str1[0];
	size_t n = str2[0] < room ? str2[0] : room;

	memmove(str1 + 1 + str1[0], str2 + 1, n);
	str1[0] = (unsigned char) (str1[0] + n);
	return str1;
}

// The difference of the first bytes that differ, compared as unsigned bytes, else -1 or 1 for the shorter or the longer
// string, 0 for equal strings.
// Not documented. Evidence: black-box observation on Mac OS X 10.14.4 (i386) (tier 2).
// Test: tests/src/text_utilities_case.c
short PLstrcmp(ConstStr255Param str1, ConstStr255Param str2)
{
	size_t n = str1[0] < str2[0] ? str1[0] : str2[0];

	for (size_t i = 1; i <= n; i++)
	{
		if (str1[i] != str2[i])
			return (short) (str1[i] - str2[i]);
	}
	return str1[0] < str2[0] ? -1 : (str1[0] > str2[0] ? 1 : 0);
}

short PLstrlen(ConstStr255Param str)
{
	return str[0];
}

// A pointer to the first byte of the string equal to ch1 (compared as an unsigned byte), NULL if there is none; the length
// byte is not part of the text.
StringPtr PLstrchr(ConstStr255Param str1, short ch1)
{
	for (size_t i = 1; i <= str1[0]; i++)
	{
		if (str1[i] == (unsigned char) ch1)
			return (StringPtr) (str1 + i);
	}
	return nullptr;
}
