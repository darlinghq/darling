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

// Calls of the Script Manager, the Text Encoding Converter and the Unicode utilities of Classic that Apple's libraries
// still bind to.

#include <CarbonCore/MacErrors.h>
#include <CarbonCore/Script.h>
#include <CarbonCore/TextCommon.h>
#include <CarbonCore/TextEncodingConverter.h>
#include <CarbonCore/UnicodeUtilities.h>
#include <CoreFoundation/CoreFoundation.h>
#include <unicode/ubrk.h>
#include <math.h>
#include <time.h>
#include <mutex>
#include <vector>

// The library exports the calls only: everything else, templates included, is hidden
#define EXPORT __attribute__((visibility("default")))
#pragma GCC visibility push(hidden)

// The scripts and the encodings are the same numbers up to the last Mac script (the base encodings 0 to 32 are the
// Script Manager's script codes). Inference (TextCommon.h documents the base encodings only).
static const TextEncodingBase kLastMacScriptBase = 32;

extern "C" {

// The Script Manager variables are the fixed values of GetScriptVariable: the call can store nothing, and says so
// (deprecated since Mac OS X 10.4; the verbs are not supported on 64-bit Mac OS X either: inference).
EXPORT OSErr SetScriptVariable(short script, short selector, long param)
{
	return paramErr;
}

EXPORT OSErr SetScriptManagerVariable(short selector, long param)
{
	return paramErr;
}

EXPORT OSStatus GetScriptInfoFromTextEncoding(TextEncoding iEncoding, ScriptCode* oTextScriptID, LangCode* oTextLanguageID)
{
	TextEncodingBase base = GetTextEncodingBase(iEncoding);
	if (!oTextScriptID || base > kLastMacScriptBase)
		return paramErr;
	*oTextScriptID = (ScriptCode) base;
	// the language is not derived from the encoding (inference): kTextLanguageDontCare
	if (oTextLanguageID)
		*oTextLanguageID = (LangCode) -128;
	return noErr;
}

EXPORT OSStatus GetTextEncodingFromScriptInfo(ScriptCode iTextScriptID, LangCode iTextLanguageID, RegionCode iTextRegionID, TextEncoding* oEncoding)
{
	// smSystemScript (-1) and kTextScriptDontCare (-128) stand for the Roman script, the only one Darling has
	if (iTextScriptID == -1 || iTextScriptID == -128)
		iTextScriptID = 0;
	if (!oEncoding || iTextScriptID < 0 || iTextScriptID > (ScriptCode) kLastMacScriptBase)
		return paramErr;
	*oEncoding = CreateTextEncoding((TextEncodingBase) iTextScriptID, 0, 0);
	return noErr;
}

EXPORT OSStatus RevertTextEncodingToScriptInfo(TextEncoding iEncoding, ScriptCode* oTextScriptID, LangCode* oTextLanguageID, Str255 oTextFontname)
{
	OSStatus status = GetScriptInfoFromTextEncoding(iEncoding, oTextScriptID, oTextLanguageID);
	if (status == noErr && oTextFontname)
		oTextFontname[0] = 0;
	return status;
}

// The encodings TECCreateConverter has converters for (TextEncodingConverter.cpp, createConverter)
static ItemCount availableEncodings(TextEncoding* out, ItemCount max)
{
	const TextEncoding all[] = {
		kTextEncodingMacRoman, kTextEncodingWindowsLatin1, kTextEncodingISOLatin1, kTextEncodingUS_ASCII,
		CreateTextEncoding(kTextEncodingUnicodeDefault, kUnicodeNoSubset, kUnicodeUTF8Format),
		CreateTextEncoding(kTextEncodingUnicodeDefault, kUnicodeNoSubset, kUnicodeUTF16Format),
		CreateTextEncoding(kTextEncodingUnicodeDefault, kUnicodeNoSubset, kUnicodeUTF16BEFormat),
		CreateTextEncoding(kTextEncodingUnicodeDefault, kUnicodeNoSubset, kUnicodeUTF16LEFormat),
		CreateTextEncoding(kTextEncodingUnicodeDefault, kUnicodeNoSubset, kUnicodeUTF32Format),
		CreateTextEncoding(kTextEncodingUnicodeDefault, kUnicodeNoSubset, kUnicodeUTF32BEFormat),
		CreateTextEncoding(kTextEncodingUnicodeDefault, kUnicodeNoSubset, kUnicodeUTF32LEFormat),
	};
	const ItemCount count = sizeof(all) / sizeof(all[0]);
	for (ItemCount i = 0; out && i < count && i < max; i++)
		out[i] = all[i];
	return count;
}

EXPORT OSStatus TECCountAvailableTextEncodings(ItemCount* numberEncodings)
{
	if (!numberEncodings)
		return paramErr;
	*numberEncodings = availableEncodings(nullptr, 0);
	return noErr;
}

EXPORT OSStatus TECGetAvailableTextEncodings(TextEncoding available[], ItemCount maxAvailableEncodings, ItemCount* actualAvailableEncodings)
{
	if (!actualAvailableEncodings || (!available && maxAvailableEncodings))
		return paramErr;
	ItemCount count = availableEncodings(available, maxAvailableEncodings);
	*actualAvailableEncodings = count < maxAvailableEncodings ? count : maxAvailableEncodings;
	return noErr;
}

EXPORT OSStatus TECCountMailTextEncodings(RegionCode locale, ItemCount* numberEncodings)
{
	if (!numberEncodings)
		return paramErr;
	*numberEncodings = 0;
	return kTECMissingTableErr;
}

EXPORT OSStatus TECGetMailTextEncodings(RegionCode locale, TextEncoding available[], ItemCount maxAvailableEncodings, ItemCount* actualAvailableEncodings)
{
	if (actualAvailableEncodings)
		*actualAvailableEncodings = 0;
	return kTECMissingTableErr;
}

EXPORT OSStatus TECCreateSniffer(TECSnifferObjectRef* encodingSniffer, const TextEncoding testEncodings[], ItemCount numTextEncodings)
{
	if (encodingSniffer)
		*encodingSniffer = nullptr;
	return kTECMissingTableErr;
}

EXPORT OSStatus TECSniffTextEncoding(TECSnifferObjectRef encodingSniffer, ConstTextPtr inputBuffer, ByteCount inputBufferLength, TextEncoding testEncodings[], ItemCount numTextEncodings, ItemCount numErrsArray[], ItemCount maxErrs, ItemCount numFeaturesArray[], ItemCount maxFeatures)
{
	return paramErr;
}

EXPORT OSStatus TECDisposeSniffer(TECSnifferObjectRef encodingSniffer)
{
	return paramErr;
}

EXPORT OSStatus TECClearSnifferContextInfo(TECSnifferObjectRef encodingSniffer)
{
	return paramErr;
}

}

// ---- Unicode type select ----

// Inference: the buffer is discarded when a key comes more than a second after the one before (the type-select timeout
// is not documented in the header; the keyboard's initial key repeat delay is of that order).
static const double kTypeSelectTimeout = 1.0;

struct OpaqueUCTypeSelectRef
{
	std::mutex lock;
	std::vector<UniChar> buffer;
	double lastEventTime = 0;
};

namespace
{
std::vector<UniChar> utf16(CFStringRef text)
{
	std::vector<UniChar> out(CFStringGetLength(text));
	CFStringGetCharacters(text, CFRangeMake(0, out.size()), out.data());
	return out;
}

// The text of Backspace, Enter, Clear and Escape (and the other control characters below space) resets the buffer
bool isResetKey(CFStringRef text)
{
	if (!text || CFStringGetLength(text) == 0)
		return false;
	UniChar c = CFStringGetCharacterAtIndex(text, 0);
	return c < 0x20 || c == 0x7F;
}

double eventTime(double given)
{
	// GetCurrentEventTime: seconds since boot
	if (given != 0)
		return given;
	struct timespec now;
	clock_gettime(CLOCK_MONOTONIC, &now);
	return now.tv_sec + now.tv_nsec / 1e9;
}

bool wouldReset(OpaqueUCTypeSelectRef* ref, CFStringRef text, double time)
{
	if (isResetKey(text))
		return !ref->buffer.empty();
	return !ref->buffer.empty() && time - ref->lastEventTime > kTypeSelectTimeout;
}
}

extern "C" {

EXPORT OSStatus UCTypeSelectCreateSelector(LocaleRef locale, LocaleOperationVariant opVariant, uint32_t options, UCTypeSelectRef* newSelector)
{
	if (!newSelector)
		return paramErr;
	*newSelector = new OpaqueUCTypeSelectRef;
	return noErr;
}

EXPORT OSStatus UCTypeSelectFlushSelectorData(UCTypeSelectRef ref)
{
	if (!ref)
		return paramErr;
	std::lock_guard<std::mutex> guard(ref->lock);
	ref->buffer.clear();
	ref->lastEventTime = 0;
	return noErr;
}

EXPORT OSStatus UCTypeSelectReleaseSelector(UCTypeSelectRef* ref)
{
	if (!ref || !*ref)
		return paramErr;
	delete *ref;
	*ref = nullptr;
	return noErr;
}

EXPORT Boolean UCTypeSelectWouldResetBuffer(UCTypeSelectRef inRef, CFStringRef inText, double inEventTime)
{
	if (!inRef)
		return false;
	std::lock_guard<std::mutex> guard(inRef->lock);
	return wouldReset(inRef, inText, eventTime(inEventTime));
}

EXPORT OSStatus UCTypeSelectAddKeyToSelector(UCTypeSelectRef inRef, CFStringRef inText, double inEventTime, Boolean* updateFlag)
{
	if (!inRef || !inText || !updateFlag)
		return paramErr;
	std::lock_guard<std::mutex> guard(inRef->lock);
	double time = eventTime(inEventTime);
	if (wouldReset(inRef, inText, time) || isResetKey(inText))
		inRef->buffer.clear();
	// a reset key only flushes: the selection stays where it is
	*updateFlag = !isResetKey(inText);
	if (*updateFlag)
	{
		std::vector<UniChar> add = utf16(inText);
		inRef->buffer.insert(inRef->buffer.end(), add.begin(), add.end());
	}
	inRef->lastEventTime = time;
	return noErr;
}

EXPORT OSStatus UCTypeSelectFindItem(UCTypeSelectRef ref, UInt32 listSize, void* listDataPtr, void* refcon, IndexToUCStringUPP userUPP, UInt32* closestItem)
{
	if (!ref || !closestItem || !userUPP)
		return paramErr;
	CFStringRef typed;
	{
		std::lock_guard<std::mutex> guard(ref->lock);
		if (ref->buffer.empty())
			return kUCTSNoKeysAddedToObjectErr;
		typed = CFStringCreateWithCharacters(nullptr, (const UniChar*) ref->buffer.data(), ref->buffer.size());
	}
	// The closest item is the first, in alphabetical order, that is not before the typed text; when every item is before
	// it, the last one. The list is walked whole, so that it does not have to be ordered.
	const CFStringCompareFlags flags = kCFCompareCaseInsensitive | kCFCompareLocalized;
	CFStringRef bestAfter = nullptr, bestBefore = nullptr;
	UInt32 indexAfter = 0, indexBefore = 0;
	bool any = false;
	for (UInt32 i = 0; i < listSize; i++)
	{
		CFStringRef item = nullptr;
		UCTypeSelectOptions options = 0;
		if (!userUPP(i, listDataPtr, refcon, &item, &options) || !item)
			break;
		any = true;
		CFRetain(item);
		if (options & kUCTSOptionsReleaseStringMask)
			CFRelease(item);
		bool before = CFStringCompare(item, typed, flags) == kCFCompareLessThan;
		CFStringRef& best = before ? bestBefore : bestAfter;
		UInt32& bestIndex = before ? indexBefore : indexAfter;
		bool better = !best || (before ? CFStringCompare(item, best, flags) == kCFCompareGreaterThan
		                               : CFStringCompare(item, best, flags) == kCFCompareLessThan);
		if (better)
		{
			if (best)
				CFRelease(best);
			best = item;
			bestIndex = i;
		}
		else
			CFRelease(item);
	}
	CFRelease(typed);
	OSStatus status = noErr;
	if (!any)
		status = kUCTSSearchListErr;
	else
		*closestItem = bestAfter ? indexAfter : indexBefore;
	if (bestAfter)
		CFRelease(bestAfter);
	if (bestBefore)
		CFRelease(bestBefore);
	return status;
}

}

// ---- Text boundaries ----

struct OpaqueTextBreakLocatorRef
{
	UCTextBreakType types;
};

namespace
{
// The paragraph boundaries: after a line feed, a carriage return (and a line feed that follows it), NEL, the line and
// paragraph separators
bool afterParagraphEnd(const UniChar* text, UniCharCount length, UniCharCount offset)
{
	if (offset == 0 || offset > length)
		return false;
	UniChar prev = text[offset - 1];
	if (prev == 0x0D)
		return offset == length || text[offset] != 0x0A;
	return prev == 0x0A || prev == 0x85 || prev == 0x2028 || prev == 0x2029;
}

// The boundary of the kind: at or after offset (forward), at or before it (backward); strictly after or before when iterating.
// Offsets are in 16-bit units; 0 and the length are always boundaries.
EXPORT OSStatus findBreak(UCTextBreakType type, UCTextBreakOptions options, const UniChar* text, UniCharCount length, UniCharCount start, UniCharCount* result)
{
	bool backwards = options & kUCTextBreakGoBackwardsMask, iterate = options & kUCTextBreakIterateMask;
	if (type == kUCTextBreakParagraphMask)
	{
		UniCharCount o = start;
		if (iterate)
			o = backwards ? (o ? o - 1 : 0) : (o < length ? o + 1 : length);
		while (o > 0 && o < length && !afterParagraphEnd(text, length, o))
			o += backwards ? -1 : 1;
		*result = o;
		return noErr;
	}
	UBreakIteratorType kind = type == kUCTextBreakWordMask ? UBRK_WORD : (type == kUCTextBreakLineMask ? UBRK_LINE : UBRK_CHARACTER);
	UErrorCode error = U_ZERO_ERROR;
	UBreakIterator* it = ubrk_open(kind, "", (const UChar*) text, (int32_t) length, &error);
	if (U_FAILURE(error))
		return paramErr;
	int32_t from = (int32_t) start, found;
	if (backwards)
		found = iterate ? ubrk_preceding(it, from) : ubrk_preceding(it, from + 1);
	else
		found = iterate ? ubrk_following(it, from) : (from == 0 ? ubrk_first(it) : ubrk_following(it, from - 1));
	ubrk_close(it);
	// no boundary further on: the text ends (forward) or starts (backward) there
	*result = found == UBRK_DONE ? (backwards ? 0 : length) : (UniCharCount) found;
	return noErr;
}
}

extern "C" {

EXPORT OSStatus UCCreateTextBreakLocator(LocaleRef locale, LocaleOperationVariant opVariant, UCTextBreakType breakTypes, TextBreakLocatorRef* breakRef)
{
	if (!breakRef)
		return paramErr;
	if (!breakTypes)
		return kUCTextBreakLocatorMissingType;
	*breakRef = new OpaqueTextBreakLocatorRef{breakTypes};
	return noErr;
}

EXPORT OSStatus UCFindTextBreak(TextBreakLocatorRef breakRef, UCTextBreakType breakType, UCTextBreakOptions options, const UniChar* textPtr, UniCharCount textLength, UniCharArrayOffset startOffset, UniCharArrayOffset* breakOffset)
{
	if (!breakRef || !breakOffset || (!textPtr && textLength) || startOffset > textLength)
		return paramErr;
	// the one kind asked for must be one the locator was made for
	if (breakType == 0 || (breakType & (breakType - 1)) != 0 || !(breakType & breakRef->types))
		return kUCTextBreakLocatorMissingType;
	if (breakType == kUCTextBreakClusterMask)
		breakType = kUCTextBreakCharMask;
	UniCharCount result;
	OSStatus status = findBreak(breakType, options, textPtr, textLength, startOffset, &result);
	if (status == noErr)
		*breakOffset = (UniCharArrayOffset) result;
	return status;
}

EXPORT OSStatus UCDisposeTextBreakLocator(TextBreakLocatorRef* breakRef)
{
	if (!breakRef || !*breakRef)
		return paramErr;
	delete *breakRef;
	*breakRef = nullptr;
	return noErr;
}

}
