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

#include <CarbonCore/MacErrors.h>
#include <CarbonCore/MacMemory.h>
#include <CarbonCore/Script.h>
#include <CarbonCore/UnicodeUtilities.h>
#include <CoreFoundation/CoreFoundation.h>
#include <atomic>
#include <string.h>
#include <mutex>
#include <vector>
#include <array>
#include <string>

// ---- Region code -----------------------------------------------------------------------------

struct RegionEntry
{
	const char* language;
	const char* country;
	long region;
};

// Locales of the region codes, as listed beside them in the public header.
static const RegionEntry kRegions[] = {
	{ "en", "US", verUS }, { "fr", "FR", verFrance }, { "en", "GB", verBritain }, { "de", "DE", verGermany },
	{ "it", "IT", verItaly }, { "nl", "NL", verNetherlands }, { "nl", "BE", verFlemish }, { "sv", "SE", verSweden },
	{ "es", "ES", verSpain }, { "da", "DK", verDenmark }, { "pt", "PT", verPortugal }, { "fr", "CA", verFrCanada },
	{ "nb", "NO", verNorway }, { "no", "NO", verNorway }, { "he", "IL", verIsrael }, { "ja", "JP", verJapan },
	{ "en", "AU", verAustralia }, { "fi", "FI", verFinland }, { "fr", "CH", verFrSwiss }, { "de", "CH", verGrSwiss },
	{ "el", "GR", verGreece }, { "is", "IS", verIceland }, { "mt", "MT", verMalta }, { "tr", "TR", verTurkey },
	{ "it", "CH", verItalianSwiss }, { "ro", "RO", verRomania }, { "lt", "LT", verLithuania }, { "pl", "PL", verPoland },
	{ "hu", "HU", verHungary }, { "et", "EE", verEstonia }, { "lv", "LV", verLatvia }, { "fa", "IR", verIran },
	{ "ru", "RU", verRussia }, { "ko", "KR", verKorea }, { "zh", "CN", verChina }, { "zh", "TW", verTaiwan },
	{ "th", "TH", verThailand }, { "cs", "CZ", verCzech }, { "sk", "SK", verSlovak }, { "uk", "UA", verUkraine },
	{ "sl", "SI", verSlovenian }, { "hr", "HR", verCroatia }, { "pt", "BR", verBrazil }, { "bg", "BG", verBulgaria },
	{ "ca", "ES", verCatalonia }, { "en", "CA", verEngCanada },
};

static long currentRegionCode()
{
	long region = verUS;
	CFLocaleRef locale = CFLocaleCopyCurrent();
	if (!locale)
		return region;

	char language[16] = "", country[16] = "";
	CFStringRef value = (CFStringRef) CFLocaleGetValue(locale, kCFLocaleLanguageCode);
	if (value)
		CFStringGetCString(value, language, sizeof(language), kCFStringEncodingUTF8);
	value = (CFStringRef) CFLocaleGetValue(locale, kCFLocaleCountryCode);
	if (value)
		CFStringGetCString(value, country, sizeof(country), kCFStringEncodingUTF8);
	CFRelease(locale);

	for (const RegionEntry& entry : kRegions)
	{
		if (strcmp(entry.language, language) == 0 && strcmp(entry.country, country) == 0)
			return entry.region;
	}
	return region;
}

// ---- KCHR cache ------------------------------------------------------------------------------

// The layout of the block smKCHRCache points at is that of a 'KCHR' resource, with the counts in
// the byte order of the host: a version word, the table number for each of the 256 values of the
// modifier byte (the high byte of EventRecord.modifiers), the number of 128-entry character tables,
// the tables (Mac Roman character per virtual key code), and the number of dead-key records.
// Dead keys are not generated: the layouts Darling builds hold no dead-key states.
static const size_t kKCHRTableCount = 256;

static std::string buildKCHR(const UCKeyboardLayout* layout)
{
	std::vector<std::array<uint8_t, 128>> tables;
	uint8_t tableIndex[kKCHRTableCount];

	for (size_t modifiers = 0; modifiers < kKCHRTableCount; modifiers++)
	{
		std::array<uint8_t, 128> table;
		for (UInt16 key = 0; key < 128; key++)
		{
			UInt32 deadKeyState = 0;
			UniChar chars[4];
			UniCharCount length = 0;
			table[key] = 0;

			if (UCKeyTranslate(layout, key, kUCKeyActionDown, (UInt32) modifiers, 0, kUCKeyTranslateNoDeadKeysMask, &deadKeyState, 4, &length, chars) != noErr || length != 1)
				continue;

			if (chars[0] < 0x80)
				table[key] = (uint8_t) chars[0];
			else
			{
				CFStringRef str = CFStringCreateWithCharacters(nullptr, chars, 1);
				UInt8 byte = 0;
				CFIndex used = 0;
				if (str && CFStringGetBytes(str, CFRangeMake(0, 1), kCFStringEncodingMacRoman, 0, false, &byte, 1, &used) == 1 && used == 1)
					table[key] = byte;
				if (str)
					CFRelease(str);
			}
		}

		size_t found = 0;
		while (found < tables.size() && tables[found] != table)
			found++;
		if (found == tables.size())
			tables.push_back(table);
		tableIndex[modifiers] = (uint8_t) found;
	}

	std::string blob;
	const uint16_t version = 0;
	const uint16_t tableCount = (uint16_t) tables.size();
	const uint16_t deadKeyCount = 0;
	blob.append((const char*) &version, 2);
	blob.append((const char*) tableIndex, sizeof(tableIndex));
	blob.append((const char*) &tableCount, 2);
	for (const auto& table : tables)
		blob.append((const char*) table.data(), table.size());
	blob.append((const char*) &deadKeyCount, 2);
	return blob;
}

// The current keyboard layout belongs to HIToolbox (Text Input Sources), which sits above
// CarbonCore. HIToolbox registers a provider when it is loaded; the provider returns the
// 'uchr' data of the current layout (a retained CFData) or NULL. Without a provider, or when it
// returns nothing, the cache is made from a built-in US layout.
typedef CFDataRef (*KeyboardLayoutProvider)(void);
static std::atomic<KeyboardLayoutProvider> g_layoutProvider{nullptr};

extern "C" __attribute__((visibility("default")))
void CarbonCoreSetKeyboardLayoutProvider(KeyboardLayoutProvider provider)
{
	g_layoutProvider = provider;
}

// US keyboard, virtual key codes 0x00-0x35: the unshifted character (0 for none).
static const char kUSPlain[0x36] = {
	'a', 's', 'd', 'f', 'h', 'g', 'z', 'x', 'c', 'v', 0, 'b', 'q', 'w', 'e', 'r',
	'y', 't', '1', '2', '3', '4', '6', '5', '=', '9', '7', '-', '8', '0', ']', 'o',
	'u', '[', 'i', 'p', '\r', 'l', 'j', '\'', 'k', ';', '\\', ',', '/', 'n', 'm', '.',
	'\t', ' ', '`', 8, 0, 0x1b,
};

static char usShifted(char c)
{
	if (c >= 'a' && c <= 'z')
		return c - 'a' + 'A';
	const char* from = "1234567890-=[]\\;',./`";
	const char* to = "!@#$%^&*()_+{}|:\"<>?~";
	const char* at = strchr(from, c);
	return (c && at) ? to[at - from] : c;
}

static std::string buildFallbackKCHR()
{
	uint8_t tables[3][128];
	memset(tables, 0, sizeof(tables));
	for (int key = 0; key < 0x36; key++)
	{
		char c = kUSPlain[key];
		tables[0][key] = c;
		tables[1][key] = usShifted(c);
		tables[2][key] = (c >= 'a' && c <= 'z') ? (c & 0x1f) : c;
	}

	uint8_t tableIndex[256];
	for (int m = 0; m < 256; m++)
		tableIndex[m] = (m & 0x90) ? 2 : (m & 0x06) ? 1 : 0; // control, then shift and caps lock

	std::string blob;
	const uint16_t version = 0, tableCount = 3, deadKeyCount = 0;
	blob.append((const char*) &version, 2);
	blob.append((const char*) tableIndex, sizeof(tableIndex));
	blob.append((const char*) &tableCount, 2);
	blob.append((const char*) tables, sizeof(tables));
	blob.append((const char*) &deadKeyCount, 2);
	return blob;
}

static std::mutex g_kchrLock;
// Blocks handed out stay valid for the life of the process, as the cache does on macOS; a new one
// is built only when the keyboard layout changes.
static std::vector<std::string*> g_kchrBlocks;
static std::string g_kchrSource;

static const void* kchrCache()
{
	std::string source;
	bool fallback = true;
	KeyboardLayoutProvider provider = g_layoutProvider;
	CFDataRef data = provider ? provider() : nullptr;
	if (data)
	{
		source.assign((const char*) CFDataGetBytePtr(data), CFDataGetLength(data));
		CFRelease(data);
		fallback = false;
	}
	else
		source = "us-default";

	std::lock_guard<std::mutex> lock(g_kchrLock);
	if (g_kchrBlocks.empty() || source != g_kchrSource)
	{
		g_kchrBlocks.push_back(new std::string(fallback ? buildFallbackKCHR() : buildKCHR((const UCKeyboardLayout*) source.data())));
		g_kchrSource = source;
	}
	return g_kchrBlocks.back()->data();
}

// The Script Manager environment variables a program has stored with SetScriptManagerVariable, which GetScriptManagerVariable
// answers instead of its fixed values. The verbs are the even numbers 0 to 40 (the Script Manager's variable codes).
static const int kSMVerbCount = 21;
static std::atomic<long> g_smvValue[kSMVerbCount];
static std::atomic<bool> g_smvStored[kSMVerbCount];

// QUIRK: the selectors other than the four of 64-bit headers (smSysScript, smKeyScript, smKCHRCache,
// smRegionCode) still answer: smVersion is 0x1000, smIntlForce and smKeyDisableState 255, and the
// selectors that report state (smMunged, smBidirect, smFontForce, smForced, smDefault, smPrint,
// smSysScript, smLastScript, smKeyScript, smSysRef, smKeyCache, smKeySwap, smGenFlags, smOverride,
// smCharPortion) 0; a selector that does not exist also gives 0. smEnabled and smDoubleByte are 1
// and 0, the answer for a system with only the Roman script (the Mac observed had more scripts
// enabled). Evidence: black-box observation on macOS 10.14.4, i386 and x86_64 (tier 2),
// vd-upstream/mac-probes/v665-sm.c.
// Test: tests/src/script_manager_variables.c
long GetScriptManagerVariable(short selector)
{
	if (selector >= 0 && selector <= 40 && (selector & 1) == 0 && g_smvStored[selector / 2])
		return g_smvValue[selector / 2];
	switch (selector)
	{
		case smVersion: return 0x1000;
		case smEnabled: return 1;
		case smIntlForce: return 255;
		case smKeyDisableState: return 255;
		case smKCHRCache: return (long) kchrCache();
		case smRegionCode: return currentRegionCode();
		default: return 0;
	}
}

// QUIRK: SetScriptManagerVariable stores the value for the verbs 0 to 40 that are even numbers, and GetScriptManagerVariable
// answers it from then on, with noErr; a value of smGenFlags (30) is accepted and not kept, and so is one of smKCHRCache (38:
// the block belongs to the keyboard layout; inference, not observed). Any other verb (an odd number, 42 and above, a negative
// number) gives smBadVerb (-1) and stores nothing. Not documented. Evidence: black-box observation on macOS 10.14.4 i386 (tier 2),
// vd-upstream/mac-probes/sm-set-probe.py.
// Test: tests/src/script_manager_variables.c (script_manager_quirk_set_variables)
OSErr SetScriptManagerVariable(short selector, long param)
{
	if (selector < 0 || selector > 40 || (selector & 1))
		return smBadVerb;
	if (selector != 30 && selector != 38)
	{
		g_smvValue[selector / 2] = param;
		g_smvStored[selector / 2] = true;
	}
	return noErr;
}

// QUIRK: SetScriptVariable for the Roman script (0) and the system script (-1) gives noErr for the verbs that are even numbers
// up to 40 and stores nothing (GetScriptVariable answers what it did); another even verb is noErr too and an odd verb or
// one above 40 gives smBadVerb (-1); a script that is not installed (only Roman is) gives smBadScript (-2). Not documented. Evidence: black-box
// observation on macOS 10.14.4 i386 (tier 2): the Mac had several scripts installed, so only the not installed script 99 was
// observed to give -2, and the verb results of scripts 0 and -1 are the observed ones; vd-upstream/mac-probes/sm-set-probe.py.
// Test: tests/src/script_manager_variables.c (script_manager_quirk_set_script_variable)
extern "C" OSErr SetScriptVariable(short script, short selector, long param)
{
	if (script != smRoman && script != smSystemScript)
		return smBadScript;
	if (selector > 40 || (selector & 1))
		return smBadVerb;
	return noErr;
}

// Both are in the 64-bit CarbonCore as well, although the header of Apple hides them there
// QUIRK: every font belongs to the Roman script (0), whatever the font number. Not documented.
// Evidence: black-box observation on macOS 10.14.4 i386 (tier 2), font numbers 0-29, -1 and 20000.
// Test: tests/src/text_utilities.c (text_utilities_quirk_font_to_script_is_roman)
extern "C" short FontToScript(short fontNumber)
{
	return smRoman;
}


// QUIRK: for the Roman script (and the system script, -1) the variables that exist are the version
// (selector 0, 0x1000), 4 (255), 12 (1024), 14 (3) and 22 (263); the other selectors give 0, and so
// does every script that is not installed (only the Roman script is). Not documented. Evidence:
// black-box observation on macOS 10.14.4 i386 (tier 2), script 0, selectors 0-39,
// vd-upstream/mac-probes/rl1202-script-probe.c.
// Test: tests/src/text_utilities.c (text_utilities_quirk_script_variables_roman)
extern "C" long GetScriptVariable(short script, short selector)
{
	if (script != smRoman && script != smSystemScript)
		return 0;
	switch (selector)
	{
		case 0: return 0x1000;
		case 4: return 255;
		case 12: return 1024;
		case 14: return 3;
		case 22: return 263;
		default: return 0;
	}
}

// The lead and trail bytes of the double byte scripts. The Roman script and every other script have
// single byte characters.
static bool isLeadByte(ScriptCode script, unsigned char b)
{
	switch (script)
	{
		case smJapanese:
			return (b >= 0x81 && b <= 0x9F) || (b >= 0xE0 && b <= 0xFC);
		case smTradChinese:
			return b >= 0xA1 && b <= 0xFC;
		case smKorean:
			return b >= 0xA1 && b <= 0xFE;
		case smSimpChinese:
			return b >= 0xA1 && b <= 0xFC;
		default:
			return false;
	}
}

static bool isTrailByte(ScriptCode script, unsigned char b)
{
	switch (script)
	{
		case smJapanese:
			return (b >= 0x40 && b <= 0x7E) || (b >= 0x80 && b <= 0xFC);
		case smTradChinese:
			return (b >= 0x40 && b <= 0x7E) || (b >= 0xA1 && b <= 0xFE);
		case smKorean:
			return (b >= 0x41 && b <= 0x7D) || (b >= 0x81 && b <= 0xFE);
		case smSimpChinese:
			return b >= 0xA1 && b <= 0xFE;
		default:
			return false;
	}
}

// The kind of byte at textOffset: smSingleByte, smFirstByte or smLastByte of a two byte character. The
// text is read from its start, as the lead byte of a character is only known from the bytes before it.
// QUIRK: the byte ranges are those observed. Lead bytes: Japanese 0x81-0x9F and 0xE0-0xFC, traditional and
// simplified Chinese 0xA1-0xFC, Korean 0xA1-0xFE. Second bytes: Japanese 0x40-0x7E and 0x80-0xFC, traditional
// Chinese 0x40-0x7E and 0xA1-0xFE, simplified Chinese 0xA1-0xFE, Korean 0x41-0x7D and 0x81-0xFE. A lead byte is
// reported as such whatever follows it; a byte that cannot be its second byte is then a character of its own.
// Not documented. Evidence: black-box observation on macOS 10.14.4 i386 and x86_64 (tier 2), every byte value.
// Test: tests/src/script_manager_64bit.c, tests/src/text_utilities.c
extern "C" short CharacterByteType(Ptr textBuf, short textOffset, ScriptCode script)
{
	if (!textBuf || textOffset < 0)
		return smSingleByte;
	const unsigned char* text = (const unsigned char*) textBuf;
	short pos = 0;
	while (pos <= textOffset)
	{
		bool lead = isLeadByte(script, text[pos]);
		if (textOffset == pos)
			return lead ? smFirstByte : smSingleByte;
		if (lead && isTrailByte(script, text[pos + 1]))
		{
			if (textOffset == pos + 1)
				return smLastByte;
			pos += 2;
		}
		else
			pos++;
	}
	return smSingleByte;
}

// QUIRK: CoreServices exports TUCharacterByteType too, which no public header declares. It takes the arguments of
// CharacterByteType and gives the same answer. Evidence: black-box observation on macOS 10.14.4 x86_64 (tier 2): equal
// results for every first and second byte in the four double byte scripts and for the scripts 0, -1, -2 and 99.
// Test: tests/src/script_manager_64bit.c
extern "C" short TUCharacterByteType(Ptr textBuf, short textOffset, ScriptCode script)
{
	return CharacterByteType(textBuf, textOffset, script);
}

// The script of the font that text is set in (FontScript), the script of the international resources (IntlScript) and the
// script of the keyboard (KeyScript): a system with only the Roman script has the Roman script for all three, and KeyScript has
// no other script to switch to. Inside Macintosh: Text, Script Manager. Observed on macOS 10.14.4 i386 (FontScript and
// IntlScript are 0, KeyScript changes no variable); vd-upstream/mac-probes/sm-set-probe.py.
extern "C" short FontScript(void)
{
	return smRoman;
}

extern "C" short IntlScript(void)
{
	return smRoman;
}

#if !__LP64__
void KeyScript(short code)
{
	(void) code;
}
#endif

// The classification of the 256 characters of the Roman script as CharacterType answers it, as runs: from the character code
// on, up to the next run, the character has this value (smcTypeMask, smcClassMask and smcUpperMask bits of CharacterType:
// the type is 0 punctuation, 1 ASCII letter or 7 a letter beyond ASCII; the class 0x0100 a digit, 0x0200 a symbol, 0x0300 white
// space or a control character; 0x4000 an upper case letter). Not documented as a table. Evidence: black-box observation on
// macOS 10.14.4 i386 (tier 2), script 0 and the system script, every character code; vd-upstream/mac-probes/sm-set-probe.py.
// Test: tests/src/script_manager_variables.c (script_manager_quirk_character_type)
static const struct { uint8_t from; uint16_t value; } kRomanCharacterRuns[] = {
	{ 0, 0x0300 }, { 1, 0x0200 }, { 9, 0x0300 }, { 11, 0x0200 }, { 13, 0x0300 }, { 14, 0x0200 },
	{ 32, 0x0300 }, { 33, 0x0000 }, { 35, 0x0200 }, { 39, 0x0000 }, { 42, 0x0200 }, { 44, 0x0000 },
	{ 48, 0x0100 }, { 58, 0x0000 }, { 60, 0x0200 }, { 63, 0x0000 }, { 64, 0x0200 }, { 65, 0x4001 },
	{ 91, 0x0000 }, { 92, 0x0200 }, { 93, 0x0000 }, { 94, 0x0200 }, { 97, 0x0001 }, { 123, 0x0000 },
	{ 124, 0x0200 }, { 125, 0x0000 }, { 126, 0x0200 }, { 128, 0x4007 }, { 135, 0x0007 }, { 160, 0x0200 },
	{ 167, 0x0007 }, { 168, 0x0200 }, { 174, 0x4007 }, { 176, 0x0200 }, { 190, 0x0007 }, { 192, 0x0200 },
	{ 199, 0x0000 }, { 202, 0x0200 }, { 203, 0x4007 }, { 207, 0x0007 }, { 208, 0x0200 }, { 209, 0x0000 },
	{ 214, 0x0200 }, { 216, 0x0007 }, { 217, 0x4007 }, { 218, 0x0200 }, { 222, 0x0007 }, { 224, 0x0200 },
	{ 229, 0x4007 }, { 240, 0x0200 }, { 241, 0x4007 }, { 245, 0x0007 }, { 246, 0x0200 }
};

// A system with only the Roman script classifies every character as the Roman script does
extern "C" short CharacterType(Ptr textBuf, short textOffset, ScriptCode script)
{
	if (!textBuf)
		return 0;
	uint8_t c = (uint8_t) textBuf[textOffset];
	uint16_t value = 0;
	for (const auto& run : kRomanCharacterRuns)
	{
		if (run.from > c)
			break;
		value = run.value;
	}
	return (short) value;
}

// The Roman script has no double-byte characters and needs no parse table: every entry is 0 and the answer is true. A script
// that is not installed gives false and leaves the table alone. Observed on macOS 10.14.4 i386 (tier 2) for the Roman script
// and the system script, whose table is all zero.
// Test: tests/src/script_manager_variables.c (script_manager_quirk_fill_parse_table)
extern "C" Boolean FillParseTable(CharByteTable table, ScriptCode script)
{
	if (script != smRoman && script != smSystemScript)
		return false;
	if (table)
		memset(table, 0, 256);
	return true;
}

#if !__LP64__
// Which script the first characters of the text belong to: a system with only the Roman script has one run, all the text.
// Observed on macOS 10.14.4 i386 (tier 2): result 0 and the whole length used (0 for empty text).
// Test: tests/src/script_manager_variables.c (script_manager_quirk_find_script_run)
ScriptRunStatus FindScriptRun(Ptr textPtr, long textLen, long* lenUsedp)
{
	if (lenUsedp)
		*lenUsedp = textLen > 0 ? textLen : 0;
	ScriptRunStatus status = { smRoman, 0 };
	return status;
}
#endif

// Converts the text in srcHandle into dstHandle as the target says: smTransLower or smTransUpper change the case (the
// letters of Mac Roman, the accented ones included), smTransAscii and smTransNative change nothing in the Roman script.
// The characters that the other case has no Mac Roman character for stay as they are. srcMask selects characters of which
// kind are converted and the Roman script has one kind only. The destination handle is resized to the text. Observed on
// macOS 10.14.4 i386 (tier 2): result 0 for every target and mask observed, upper case of 0x8A (a with diaeresis) is 0x80.
// Test: tests/src/script_manager_variables.c (script_manager_quirk_transliterate)
static uint8_t romanCase(uint8_t c, bool upper)
{
	if (c < 0x80)
	{
		if (upper)
			return (c >= 'a' && c <= 'z') ? c - 32 : c;
		return (c >= 'A' && c <= 'Z') ? c + 32 : c;
	}
	CFStringRef str = CFStringCreateWithBytes(nullptr, &c, 1, kCFStringEncodingMacRoman, false);
	if (!str)
		return c;
	CFMutableStringRef copy = CFStringCreateMutableCopy(nullptr, 0, str);
	CFRelease(str);
	if (!copy)
		return c;
	if (upper)
		CFStringUppercase(copy, nullptr);
	else
		CFStringLowercase(copy, nullptr);
	uint8_t out = c;
	CFIndex used = 0;
	if (CFStringGetLength(copy) == 1 && CFStringGetBytes(copy, CFRangeMake(0, 1), kCFStringEncodingMacRoman, 0, false, &out, 1, &used) != 1)
		out = c;
	CFRelease(copy);
	return out;
}

extern "C" short TransliterateText(Handle srcHandle, Handle dstHandle, short target, long srcMask, ScriptCode script)
{
	if (!srcHandle || !dstHandle)
		return paramErr;
	Size size = GetHandleSize(srcHandle);
	SetHandleSize(dstHandle, size);
	if (MemError() != noErr)
		return MemError();
	const uint8_t* in = (const uint8_t*) *srcHandle;
	uint8_t* out = (uint8_t*) *dstHandle;
	bool lower = (target & smTransLower) != 0, upper = (target & smTransUpper) != 0;
	for (Size i = 0; i < size; i++)
		out[i] = upper ? romanCase(in[i], true) : lower ? romanCase(in[i], false) : in[i];
	return noErr;
}

#if !__LP64__
// The older form of TransliterateText, for the system script
short Transliterate(Handle srcHandle, Handle dstHandle, short target, long srcMask)
{
	return TransliterateText(srcHandle, dstHandle, target, srcMask, smSystemScript);
}
#endif

// The direction SetSysDirection gave; until then the one of the preferred language
static bool g_sysDirectionSet;
static short g_sysDirection;

extern "C" void SetSysDirection(short newDirection)
{
	g_sysDirection = newDirection;
	g_sysDirectionSet = true;
}

// The direction of the system script: 0 for left to right, -1 for right to left.
extern "C" short GetSysDirection(void)
{
	short direction = 0;
	if (g_sysDirectionSet)
		return g_sysDirection;
	CFArrayRef languages = CFLocaleCopyPreferredLanguages();
	if (languages && CFArrayGetCount(languages) > 0)
	{
		CFStringRef language = (CFStringRef) CFArrayGetValueAtIndex(languages, 0);
		CFLocaleLanguageDirection dir = CFLocaleGetLanguageCharacterDirection(language);
		if (dir == kCFLocaleLanguageDirectionRightToLeft)
			direction = -1;
	}
	if (languages)
		CFRelease(languages);
	return direction;
}

// The International Utilities calls about the resources (Inside Macintosh: Text, "International Resources"): GetIntlResource keeps no
// cache of its own, so ClearIntlResourceCache has nothing to clear; a table that is not there is a NIL handle with offset and length 0.
extern "C" void ClearIntlResourceCache(void)
{
}

extern "C" void GetIntlResourceTable(ScriptCode script, short tableCode, Handle* itlHandle, long* offset, long* length)
{
	(void) script;
	(void) tableCode;
	if (itlHandle)
		*itlHandle = NULL;
	if (offset)
		*offset = 0;
	if (length)
		*length = 0;
}

// metricSys is byte 29 of the 32 byte Intl0Rec, 0xFF for the metric system
extern "C" Boolean IsMetric(void)
{
	enum { kMetricSys = 29, kItl0Size = 32 };
	Handle itl0 = GetIntlResource(0);

	return itl0 && *itl0 && GetHandleSize(itl0) >= kItl0Size && (*itl0)[kMetricSys] != 0;
}

