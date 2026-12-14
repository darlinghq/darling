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
#include <mutex>
#include <string>

// The scripts and the encodings are the same numbers up to the last Mac script (the base encodings 0 to 32 are the
// Script Manager's script codes). Inference (TextCommon.h documents the base encodings only).
static const TextEncodingBase kLastMacScriptBase = 32;

extern "C" {

// The Script Manager variables are the fixed values of GetScriptVariable: the call can store nothing, and says so
// (deprecated since Mac OS X 10.4; the verbs are not supported on 64-bit Mac OS X either: inference).
OSErr SetScriptVariable(short script, short selector, long param)
{
	return paramErr;
}

OSErr SetScriptManagerVariable(short selector, long param)
{
	return paramErr;
}

OSStatus GetScriptInfoFromTextEncoding(TextEncoding iEncoding, ScriptCode* oTextScriptID, LangCode* oTextLanguageID)
{
	TextEncodingBase base = GetTextEncodingBase(iEncoding);
	if (!oTextScriptID || !oTextLanguageID || base > kLastMacScriptBase)
		return paramErr;
	*oTextScriptID = (ScriptCode) base;
	*oTextLanguageID = (LangCode) -1;	// kTextLanguageDontCare
	return noErr;
}

OSStatus GetTextEncodingFromScriptInfo(ScriptCode iTextScriptID, LangCode iTextLanguageID, RegionCode iTextRegionID, TextEncoding* oEncoding)
{
	if (!oEncoding || iTextScriptID < 0 || iTextScriptID > (ScriptCode) kLastMacScriptBase)
		return paramErr;
	*oEncoding = CreateTextEncoding((TextEncodingBase) iTextScriptID, 0, 0);
	return noErr;
}

OSStatus RevertTextEncodingToScriptInfo(TextEncoding iEncoding, ScriptCode* oTextScriptID, LangCode* oTextLanguageID, Str255 oTextFontname)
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

OSStatus TECCountAvailableTextEncodings(ItemCount* numberEncodings)
{
	if (!numberEncodings)
		return paramErr;
	*numberEncodings = availableEncodings(nullptr, 0);
	return noErr;
}

OSStatus TECGetAvailableTextEncodings(TextEncoding available[], ItemCount maxAvailableEncodings, ItemCount* actualAvailableEncodings)
{
	if (!actualAvailableEncodings || (!available && maxAvailableEncodings))
		return paramErr;
	ItemCount count = availableEncodings(available, maxAvailableEncodings);
	*actualAvailableEncodings = count < maxAvailableEncodings ? count : maxAvailableEncodings;
	return noErr;
}

OSStatus TECCountMailTextEncodings(RegionCode locale, ItemCount* numberEncodings)
{
	if (!numberEncodings)
		return paramErr;
	*numberEncodings = 0;
	return kTECMissingTableErr;
}

OSStatus TECGetMailTextEncodings(RegionCode locale, TextEncoding available[], ItemCount maxAvailableEncodings, ItemCount* actualAvailableEncodings)
{
	if (actualAvailableEncodings)
		*actualAvailableEncodings = 0;
	return kTECMissingTableErr;
}

OSStatus TECCreateSniffer(TECSnifferObjectRef* encodingSniffer, const TextEncoding testEncodings[], ItemCount numTextEncodings)
{
	if (encodingSniffer)
		*encodingSniffer = nullptr;
	return kTECMissingTableErr;
}

OSStatus TECSniffTextEncoding(TECSnifferObjectRef encodingSniffer, ConstTextPtr inputBuffer, ByteCount inputBufferLength, TextEncoding testEncodings[], ItemCount numTextEncodings, ItemCount numErrsArray[], ItemCount maxErrs, ItemCount numFeaturesArray[], ItemCount maxFeatures)
{
	return paramErr;
}

OSStatus TECDisposeSniffer(TECSnifferObjectRef encodingSniffer)
{
	return paramErr;
}

OSStatus TECClearSnifferContextInfo(TECSnifferObjectRef encodingSniffer)
{
	return paramErr;
}

}

