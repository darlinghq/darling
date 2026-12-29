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

#ifndef _TEXTENCODINGCONVERTER_H
#define _TEXTENCODINGCONVERTER_H
#include <MacTypes.h>
#include "TextCommon.h"
#include <CoreFoundation/CFString.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct OpaqueTECObjectRef* TECObjectRef;

OSStatus TECCreateConverter(TECObjectRef *newEncodingConverter, TextEncoding inputEncoding, TextEncoding outputEncoding);

OSStatus TECConvertText(TECObjectRef encodingConverter, ConstTextPtr inputBuffer, ByteCount inputBufferLength, ByteCount *actualInputLength, TextPtr outputBuffer, ByteCount outputBufferLength, ByteCount *actualOutputLength);

OSStatus TECFlushText(TECObjectRef encodingConverter, TextPtr outputBuffer, ByteCount outputBufferLength, ByteCount *actualOutputLength);

OSStatus TECClearConverterContextInfo(TECObjectRef encodingConverter);

OSStatus TECGetTextEncodingFromInternetName(TextEncoding *encoding, ConstStr255Param internetName);

OSStatus TECDisposeConverter(TECObjectRef newEncodingConverter);

// The encodings the web uses in a region, the preferred one first.
OSStatus TECGetWebTextEncodings(RegionCode locale, TextEncoding *availableEncodings, ItemCount maxAvailableEncodings, ItemCount *actualAvailableEncodings);

// The encodings TECCreateConverter converts from and to
OSStatus TECCountAvailableTextEncodings(ItemCount* numberEncodings);
OSStatus TECGetAvailableTextEncodings(TextEncoding availableEncodings[], ItemCount maxAvailableEncodings, ItemCount* actualAvailableEncodings);
#if !__LP64__
OSStatus TECCountDestinationTextEncodings(TextEncoding inputEncoding, ItemCount* numberOfEncodings);
OSStatus TECGetDestinationTextEncodings(TextEncoding inputEncoding, TextEncoding destinationEncodings[],
	ItemCount maxDestinationEncodings, ItemCount* actualDestinationEncodings);
OSStatus TECGetTextEncodingInternetName(TextEncoding textEncoding, Str255 encodingName);
OSStatus TECGetEncodingList(TECObjectRef encodingConverter, ItemCount* numEncodings, Handle* encodingList);
OSStatus TECCountWebTextEncodings(RegionCode locale, ItemCount* numberEncodings);
OSStatus TECCountAvailableSniffers(ItemCount* numberOfEncodings);
OSStatus TECGetAvailableSniffers(TextEncoding availableSniffers[], ItemCount maxAvailableSniffers, ItemCount* actualAvailableSniffers);
#endif
// Like TECGetWebTextEncodings, there are no tables of the encodings of each region's mail: none, kTECMissingTableErr
OSStatus TECCountMailTextEncodings(RegionCode locale, ItemCount* numberEncodings);
OSStatus TECGetMailTextEncodings(RegionCode locale, TextEncoding availableEncodings[], ItemCount maxAvailableEncodings, ItemCount* actualAvailableEncodings);

#if !__LP64__
#pragma pack(push, 2)
typedef struct TECConversionInfo {
	TextEncoding sourceEncoding;
	TextEncoding destinationEncoding;
	UInt16 reserved1;
	UInt16 reserved2;
} TECConversionInfo;
#pragma pack(pop)

OSStatus TECCountDirectTextEncodingConversions(ItemCount* numberOfEncodings);
OSStatus TECGetDirectTextEncodingConversions(TECConversionInfo availableConversions[],
	ItemCount maxAvailableConversions, ItemCount* actualAvailableConversions);
OSStatus TECCreateConverterFromPath(TECObjectRef* newEncodingConverter, const TextEncoding inPath[], ItemCount inEncodings);
OSStatus TECCountSubTextEncodings(TextEncoding inputEncoding, ItemCount* numberOfEncodings);
OSStatus TECGetSubTextEncodings(TextEncoding inputEncoding, TextEncoding subEncodings[],
	ItemCount maxSubEncodings, ItemCount* actualSubEncodings);
OSStatus TECCreateOneToManyConverter(TECObjectRef* newEncodingConverter, TextEncoding inputEncoding,
	ItemCount numOutputEncodings, const TextEncoding outputEncodings[]);
OSStatus TECConvertTextToMultipleEncodings(TECObjectRef encodingConverter, ConstTextPtr inputBuffer,
	ByteCount inputBufferLength, ByteCount* actualInputLength, TextPtr outputBuffer, ByteCount outputBufferLength,
	ByteCount* actualOutputLength, TextEncodingRun outEncodingsBuffer[], ItemCount maxOutEncodingRuns, ItemCount* actualOutEncodingRuns);
OSStatus TECFlushMultipleEncodings(TECObjectRef encodingConverter, TextPtr outputBuffer, ByteCount outputBufferLength,
	ByteCount* actualOutputLength, TextEncodingRun outEncodingsBuffer[], ItemCount maxOutEncodingRuns, ItemCount* actualOutEncodingRuns);
#endif

enum {
	kTECDisableFallbacksBit = 16,
	kTECDisableLooseMappingsBit = 17,
	kTECDisableFallbacksMask = 1L << kTECDisableFallbacksBit,
	kTECDisableLooseMappingsMask = 1L << kTECDisableLooseMappingsBit
};
OSStatus TECSetBasicOptions(TECObjectRef encodingConverter, OptionBits controlFlags);

typedef UInt32 TECInternetNameUsageMask;
enum {
	kTECInternetNameDefaultUsageMask = 0,
	kTECInternetNameStrictUsageMask = 1,
	kTECInternetNameTolerantUsageMask = 2,
	kTEC_MIBEnumDontCare = -1
};
OSStatus TECCopyTextEncodingInternetNameAndMIB(TextEncoding textEncoding, TECInternetNameUsageMask usage,
	CFStringRef* encodingNamePtr, SInt32* mibEnumPtr);
OSStatus TECGetTextEncodingFromInternetNameOrMIB(TextEncoding* textEncodingPtr, TECInternetNameUsageMask usage,
	CFStringRef encodingName, SInt32 mibEnum);

typedef struct OpaqueTECSnifferObjectRef* TECSnifferObjectRef;
OSStatus TECCreateSniffer(TECSnifferObjectRef* encodingSniffer, const TextEncoding testEncodings[], ItemCount numTextEncodings);
OSStatus TECSniffTextEncoding(TECSnifferObjectRef encodingSniffer, ConstTextPtr inputBuffer, ByteCount inputBufferLength, TextEncoding testEncodings[], ItemCount numTextEncodings, ItemCount numErrsArray[], ItemCount maxErrs, ItemCount numFeaturesArray[], ItemCount maxFeatures);
OSStatus TECDisposeSniffer(TECSnifferObjectRef encodingSniffer);
OSStatus TECClearSnifferContextInfo(TECSnifferObjectRef encodingSniffer);

#ifdef __cplusplus
}
#endif

#endif

