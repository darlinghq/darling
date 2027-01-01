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

#include <CarbonCore/TextCommon.h>
#include <CarbonCore/MacErrors.h>
#include <CoreFoundation/CoreFoundation.h>
#undef U_SHOW_CPLUSPLUS_API
#define U_SHOW_CPLUSPLUS_API 0
#include <unicode/uchar.h>
#include "TextEncodingInternal.h"

// TextEncoding layout (TextCommon.h): base in bits 0-15, variant in bits 16-25
// (10 bits), format in bits 26-29 (4 bits).
TextEncodingBase GetTextEncodingBase(TextEncoding encoding)
{
	return encoding & 0xffff;
}

TextEncodingVariant GetTextEncodingVariant(TextEncoding encoding)
{
	return (encoding >> 16) & 0x3ff;
}

TextEncodingFormat GetTextEncodingFormat(TextEncoding encoding)
{
	return (encoding >> 26) & 0xf;
}

TextEncoding CreateTextEncoding(TextEncodingBase encodingBase, TextEncodingVariant encodingVariant, TextEncodingFormat encodingFormat)
{
	TextEncoding rv = encodingBase & 0xffff;
	rv |= (encodingVariant & 0x3ff) << 16;
	rv |= (encodingFormat & 0xf) << 26;
	return rv;
}

OSStatus UpgradeScriptInfoToTextEncoding(ScriptCode iTextScriptID, LangCode iTextLanguageID, RegionCode iTextRegionID, ConstStr255Param iTextFontname, TextEncoding *oTextEncoding)
{
	enum { smCurrentScript = -2, smSystemScript = -1 };

	if (!oTextEncoding)
		return paramErr;

	switch (iTextScriptID)
	{
		case 0: // smRoman, as MacRoman variant 2
			*oTextEncoding = CreateTextEncoding(0, 2, 0);
			break;
		case 1: // smJapanese
		case 2: // smTradChinese
		case 3: // smKorean
		case 4: // smArabic
		case 5: // smHebrew
			*oTextEncoding = iTextScriptID;
			break;
		case 6: // smGreek
			*oTextEncoding = CreateTextEncoding(6, 2, 0);
			break;
		case 7: // smCyrillic
			*oTextEncoding = CreateTextEncoding(7, 3, 0);
			break;
		case 25: // smSimpChinese
			*oTextEncoding = 25;
			break;
		case smCurrentScript:
		case smSystemScript:
			*oTextEncoding = CreateTextEncoding(0, 2, 0);
			break;
		default:
			return paramErr;
	}
	return noErr;
}

TextEncoding ResolveDefaultTextEncoding(TextEncoding encoding)
{
	if (GetTextEncodingVariant(encoding) != 0)
		return encoding;
	TextEncodingBase base = GetTextEncodingBase(encoding);
	TextEncoding resolved;
	if (base <= kTextEncodingMacUninterp &&
		UpgradeScriptInfoToTextEncoding(base, -128, -128, nullptr, &resolved) == noErr)
		return CreateTextEncoding(base, GetTextEncodingVariant(resolved), GetTextEncodingFormat(encoding));
	return encoding;
}

static CFStringEncoding cfEncoding(TextEncoding encoding)
{
	TextEncodingBase base = GetTextEncodingBase(encoding);
	if (!isConverterUnicodeBase(base))
		return base;
	static const CFStringEncoding formats[] = {
		kCFStringEncodingUTF16, 0x04000100, kCFStringEncodingUTF8, kCFStringEncodingUTF32,
		kCFStringEncodingUTF16BE, kCFStringEncodingUTF16LE, kCFStringEncodingUTF32BE, kCFStringEncodingUTF32LE
	};
	TextEncodingFormat format = GetTextEncodingFormat(encoding);
	return format < sizeof(formats) / sizeof(*formats) ? formats[format] : kCFStringEncodingInvalidId;
}

OSStatus GetTextEncodingName(TextEncoding iEncoding, TextEncodingNameSelector iNamePartSelector, RegionCode iPreferredRegion,
	TextEncoding iPreferredEncoding, ByteCount iOutputBufLen, ByteCount* oNameLength, RegionCode* oActualRegion,
	TextEncoding* oActualEncoding, TextPtr oEncodingName)
{
	if (!oNameLength || (iOutputBufLen && !oEncodingName) || iNamePartSelector > kTextEncodingFormatName)
		return paramErr;
	*oNameLength = 0;
	CFStringRef name = CFStringGetNameOfEncoding(cfEncoding(iEncoding));
	if (!name)
		return kTextUnsupportedEncodingErr;
	// The names are CoreFoundation's English ones; there are no localized ones
	RegionCode region = 0;
	TextEncoding actual = iPreferredEncoding;
	CFStringEncoding output = cfEncoding(actual);
	if (!CFStringIsEncodingAvailable(output))
	{
		actual = kTextEncodingMacRoman;
		output = kCFStringEncodingMacRoman;
	}
	if (iNamePartSelector == kTextEncodingBaseName)
		name = CFStringGetNameOfEncoding(cfEncoding(GetTextEncodingBase(iEncoding)));
	// QUIRK: the variant and format names are empty; a buffer that is too small gets the start of the name, with noErr.
	// Observed on Mac OS X 10.14.4 (i386, tier 2). Test: carboncore_text_paths.
	else if (iNamePartSelector != kTextEncodingFullName)
		name = CFSTR("");
	if (!name)
		return kTECItemUnavailableErr;
	if (oActualRegion)
		*oActualRegion = region;
	if (oActualEncoding)
		*oActualEncoding = actual;
	CFRange range = CFRangeMake(0, CFStringGetLength(name));
	CFIndex size = 0;
	if (CFStringGetBytes(name, range, output, 0, false, nullptr, 0, &size) != range.length)
		return kTECUnmappableElementErr;
	if ((ByteCount) size > iOutputBufLen)
		CFStringGetBytes(name, range, output, 0, false, oEncodingName, iOutputBufLen, &size);
	else
		CFStringGetBytes(name, range, output, 0, false, oEncodingName, size, nullptr);
	*oNameLength = size;
	return noErr;
}

OSStatus NearestMacTextEncodings(TextEncoding generalEncoding, TextEncoding* bestMacEncoding, TextEncoding* alternateMacEncoding)
{
	if (!bestMacEncoding)
		return paramErr;
	// QUIRK: Unicode is refused with paramErr; MacRoman gives its Euro sign variant; DOS Latin US gives MacVT100 with
	// MacRoman as the alternate, the others no alternate. Observed on Mac OS X 10.14.4 (i386, tier 2).
	// Test: carboncore_text_paths.
	*bestMacEncoding = kTextEncodingUnknown;
	if (alternateMacEncoding)
		*alternateMacEncoding = kTextEncodingUnknown;
	const TextEncodingBase base = GetTextEncodingBase(generalEncoding);
	if (base == kTextEncodingMacUnicode || (base >= kTextEncodingUnicodeDefault && base < 0x200))
		return paramErr;
	CFStringEncoding encoding = cfEncoding(generalEncoding);
	if (!CFStringIsEncodingAvailable(encoding))
		return kTextUnsupportedEncodingErr;
	if (base == kTextEncodingMacRoman)
	{
		*bestMacEncoding = CreateTextEncoding(kTextEncodingMacRoman, kMacRomanEuroSignVariant, kTextEncodingDefaultFormat);
		return noErr;
	}
	if (base == kTextEncodingDOSLatinUS)
	{
		*bestMacEncoding = 0x00FC; // MacVT100
		if (alternateMacEncoding)
			*alternateMacEncoding = kTextEncodingMacRoman;
		return noErr;
	}
	CFStringEncoding mac = CFStringGetMostCompatibleMacStringEncoding(encoding);
	if (mac == kCFStringEncodingInvalidId)
		return kTECItemUnavailableErr;
	*bestMacEncoding = ResolveDefaultTextEncoding(mac);
	return noErr;
}

OSStatus UCGetCharProperty(const UniChar* charPtr, UniCharCount textLength, UCCharPropertyType propType, UCCharPropertyValue* propValue)
{
	if (!charPtr || !textLength || !propValue)
		return paramErr;
	UChar32 scalar = charPtr[0];
	if (U16_IS_LEAD(scalar) && textLength > 1 && U16_IS_TRAIL(charPtr[1]))
		scalar = U16_GET_SUPPLEMENTARY(scalar, charPtr[1]);
	if (U_IS_SURROGATE(scalar))
		return paramErr;
	static const UCCharPropertyValue categories[U_CHAR_CATEGORY_COUNT] = {
		kUCGenlCatOtherNotAssigned, kUCGenlCatLetterUppercase, kUCGenlCatLetterLowercase, kUCGenlCatLetterTitlecase,
		kUCGenlCatLetterModifier, kUCGenlCatLetterOther, kUCGenlCatMarkNonSpacing, kUCGenlCatMarkEnclosing,
		kUCGenlCatMarkSpacingCombining, kUCGenlCatNumberDecimalDigit, kUCGenlCatNumberLetter, kUCGenlCatNumberOther,
		kUCGenlCatSeparatorSpace, kUCGenlCatSeparatorLine, kUCGenlCatSeparatorParagraph, kUCGenlCatOtherControl,
		kUCGenlCatOtherFormat, kUCGenlCatOtherPrivateUse, kUCGenlCatOtherSurrogate, kUCGenlCatPunctDash,
		kUCGenlCatPunctOpen, kUCGenlCatPunctClose, kUCGenlCatPunctConnector, kUCGenlCatPunctOther, kUCGenlCatSymbolMath,
		kUCGenlCatSymbolCurrency, kUCGenlCatSymbolModifier, kUCGenlCatSymbolOther, kUCGenlCatPunctInitialQuote, kUCGenlCatPunctFinalQuote
	};
	static const UCCharPropertyValue directions[] = {
		kUCBidiCatLeftRight, kUCBidiCatRightLeft, kUCBidiCatEuroNumber, kUCBidiCatEuroNumberSeparator,
		kUCBidiCatEuroNumberTerminator, kUCBidiCatArabicNumber, kUCBidiCatCommonNumberSeparator,
		kUCBidiCatBlockSeparator, kUCBidiCatSegmentSeparator, kUCBidiCatWhitespace, kUCBidiCatOtherNeutral,
		kUCBidiCatLeftRightEmbedding, kUCBidiCatLeftRightOverride, kUCBidiCatRightLeftArabic, kUCBidiCatRightLeftEmbedding,
		kUCBidiCatRightLeftOverride, kUCBidiCatPopDirectionalFormat, kUCBidiCatNonSpacingMark, kUCBidiCatBoundaryNeutral
	};
	switch (propType)
	{
		case kUCCharPropTypeGenlCategory:
			*propValue = categories[u_charType(scalar)];
			break;
		case kUCCharPropTypeCombiningClass:
			*propValue = u_getCombiningClass(scalar);
			break;
		case kUCCharPropTypeBidiCategory:
		{
			unsigned dir = u_charDirection(scalar);
			*propValue = dir < sizeof(directions) / sizeof(*directions) ? directions[dir] : (UCCharPropertyValue) kUCBidiCatNotApplicable;
			break;
		}
		case kUCCharPropTypeDecimalDigitValue:
			*propValue = u_charDigitValue(scalar);
			break;
		default:
			return paramErr;
	}
	return noErr;
}
