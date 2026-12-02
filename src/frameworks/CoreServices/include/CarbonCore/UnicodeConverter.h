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

#ifndef _UNICODECONVERTER_H
#define _UNICODECONVERTER_H

#include <CoreServices/MacTypes.h>
#include <CarbonCore/TextCommon.h>
#include <CarbonCore/MixedMode.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct OpaqueTextToUnicodeInfo*    TextToUnicodeInfo;
typedef struct OpaqueUnicodeToTextInfo*    UnicodeToTextInfo;
typedef struct OpaqueUnicodeToTextRunInfo* UnicodeToTextRunInfo;

typedef const TextToUnicodeInfo            ConstTextToUnicodeInfo;
typedef const UnicodeToTextInfo            ConstUnicodeToTextInfo;

typedef SInt32 UnicodeMapVersion;

enum {
	kUnicodeUseLatestMapping = -1,
	kUnicodeUseHFSPlusMapping = 4
};

struct UnicodeMapping {
	TextEncoding        unicodeEncoding;
	TextEncoding        otherEncoding;
	UnicodeMapVersion   mappingVersion;
};
typedef struct UnicodeMapping              UnicodeMapping;
typedef UnicodeMapping*                    UnicodeMappingPtr;
typedef const UnicodeMapping*              ConstUnicodeMappingPtr;

// control flags of the conversion calls
enum {
	kUnicodeUseFallbacksBit = 0,
	kUnicodeKeepInfoBit = 1,
	kUnicodeDirectionalityBits = 2,
	kUnicodeVerticalFormBit = 4,
	kUnicodeLooseMappingsBit = 5,
	kUnicodeStringUnterminatedBit = 6,
	kUnicodeTextRunBit = 7,
	kUnicodeKeepSameEncodingBit = 8,
	kUnicodeForceASCIIRangeBit = 9,
	kUnicodeNoHalfwidthCharsBit = 10,
	kUnicodeTextRunHeuristicsBit = 11,
	kUnicodeMapLineFeedToReturnBit = 12,
	kUnicodeUseExternalEncodingFormBit = 13
};

enum {
	kUnicodeUseFallbacksMask = 1L << kUnicodeUseFallbacksBit,
	kUnicodeKeepInfoMask = 1L << kUnicodeKeepInfoBit,
	kUnicodeDirectionalityMask = 3L << kUnicodeDirectionalityBits,
	kUnicodeVerticalFormMask = 1L << kUnicodeVerticalFormBit,
	kUnicodeLooseMappingsMask = 1L << kUnicodeLooseMappingsBit,
	kUnicodeStringUnterminatedMask = 1L << kUnicodeStringUnterminatedBit,
	kUnicodeTextRunMask = 1L << kUnicodeTextRunBit,
	kUnicodeKeepSameEncodingMask = 1L << kUnicodeKeepSameEncodingBit,
	kUnicodeForceASCIIRangeMask = 1L << kUnicodeForceASCIIRangeBit,
	kUnicodeNoHalfwidthCharsMask = 1L << kUnicodeNoHalfwidthCharsBit,
	kUnicodeTextRunHeuristicsMask = 1L << kUnicodeTextRunHeuristicsBit,
	kUnicodeMapLineFeedToReturnMask = 1L << kUnicodeMapLineFeedToReturnBit,
	kUnicodeUseExternalEncodingFormMask = 1L << kUnicodeUseExternalEncodingFormBit
};

enum {
	kUnicodeDefaultDirection = 0,
	kUnicodeLeftToRight = 1,
	kUnicodeRightToLeft = 2
};

enum {
	kUnicodeDefaultDirectionMask = kUnicodeDefaultDirection << kUnicodeDirectionalityBits,
	kUnicodeLeftToRightMask = kUnicodeLeftToRight << kUnicodeDirectionalityBits,
	kUnicodeRightToLeftMask = kUnicodeRightToLeft << kUnicodeDirectionalityBits
};

// filter bits of CountUnicodeMappings and QueryUnicodeMappings
enum {
	kUnicodeMatchUnicodeBaseBit = 0,
	kUnicodeMatchUnicodeVariantBit = 1,
	kUnicodeMatchUnicodeFormatBit = 2,
	kUnicodeMatchOtherBaseBit = 3,
	kUnicodeMatchOtherVariantBit = 4,
	kUnicodeMatchOtherFormatBit = 5
};

enum {
	kUnicodeMatchUnicodeBaseMask = 1L << kUnicodeMatchUnicodeBaseBit,
	kUnicodeMatchUnicodeVariantMask = 1L << kUnicodeMatchUnicodeVariantBit,
	kUnicodeMatchUnicodeFormatMask = 1L << kUnicodeMatchUnicodeFormatBit,
	kUnicodeMatchOtherBaseMask = 1L << kUnicodeMatchOtherBaseBit,
	kUnicodeMatchOtherVariantMask = 1L << kUnicodeMatchOtherVariantBit,
	kUnicodeMatchOtherFormatMask = 1L << kUnicodeMatchOtherFormatBit
};

// control flags of SetFallbackUnicodeToText
enum {
	kUnicodeFallbackSequencingBits = 0
};

enum {
	kUnicodeFallbackSequencingMask = 3L << kUnicodeFallbackSequencingBits,
	kUnicodeFallbackInterruptSafeMask = 1L << 2
};

enum {
	kUnicodeFallbackDefaultOnly = 0L,
	kUnicodeFallbackCustomOnly = 1L,
	kUnicodeFallbackDefaultFirst = 2L,
	kUnicodeFallbackCustomFirst = 3L
};

typedef OSStatus (*UnicodeToTextFallbackProcPtr)(UniChar* iSrcUniStr, ByteCount iSrcUniStrLen, ByteCount* oSrcConvLen,
	TextPtr oDestStr, ByteCount iDestStrLen, ByteCount* oDestConvLen, LogicalAddress iInfoPtr, ConstUnicodeMappingPtr iUnicodeMappingPtr);
typedef UnicodeToTextFallbackProcPtr UnicodeToTextFallbackUPP;

extern UnicodeToTextFallbackUPP NewUnicodeToTextFallbackUPP(UnicodeToTextFallbackProcPtr userRoutine);
extern void DisposeUnicodeToTextFallbackUPP(UnicodeToTextFallbackUPP userUPP);
extern OSStatus InvokeUnicodeToTextFallbackUPP(UniChar* iSrcUniStr, ByteCount iSrcUniStrLen, ByteCount* oSrcConvLen,
	TextPtr oDestStr, ByteCount iDestStrLen, ByteCount* oDestConvLen, LogicalAddress iInfoPtr,
	ConstUnicodeMappingPtr iUnicodeMappingPtr, UnicodeToTextFallbackUPP userUPP);

extern OSStatus CreateTextToUnicodeInfo(ConstUnicodeMappingPtr iUnicodeMapping, TextToUnicodeInfo* oTextToUnicodeInfo);
extern OSStatus CreateTextToUnicodeInfoByEncoding(TextEncoding iEncoding, TextToUnicodeInfo* oTextToUnicodeInfo);
extern OSStatus CreateUnicodeToTextInfo(ConstUnicodeMappingPtr iUnicodeMapping, UnicodeToTextInfo* oUnicodeToTextInfo);
extern OSStatus CreateUnicodeToTextInfoByEncoding(TextEncoding iEncoding, UnicodeToTextInfo* oUnicodeToTextInfo);

extern OSStatus CreateUnicodeToTextRunInfo(ItemCount iNumberOfMappings, const UnicodeMapping iUnicodeMappings[],
	UnicodeToTextRunInfo* oUnicodeToTextInfo);
extern OSStatus CreateUnicodeToTextRunInfoByEncoding(ItemCount iNumberOfEncodings, const TextEncoding iEncodings[],
	UnicodeToTextRunInfo* oUnicodeToTextInfo);
extern OSStatus CreateUnicodeToTextRunInfoByScriptCode(ItemCount iNumberOfScriptCodes, const ScriptCode iScripts[],
	UnicodeToTextRunInfo* oUnicodeToTextInfo);

extern OSStatus ChangeTextToUnicodeInfo(TextToUnicodeInfo ioTextToUnicodeInfo, ConstUnicodeMappingPtr iUnicodeMapping);
extern OSStatus ChangeUnicodeToTextInfo(UnicodeToTextInfo ioUnicodeToTextInfo, ConstUnicodeMappingPtr iUnicodeMapping);

extern OSStatus DisposeTextToUnicodeInfo(TextToUnicodeInfo* ioTextToUnicodeInfo);
extern OSStatus DisposeUnicodeToTextInfo(UnicodeToTextInfo* ioUnicodeToTextInfo);
extern OSStatus DisposeUnicodeToTextRunInfo(UnicodeToTextRunInfo* ioUnicodeToTextRunInfo);

extern OSStatus ConvertFromTextToUnicode(TextToUnicodeInfo iTextToUnicodeInfo, ByteCount iSourceLen,
	ConstLogicalAddress iSourceStr, OptionBits iControlFlags, ItemCount iOffsetCount, const ByteOffset iOffsetArray[],
	ItemCount* oOffsetCount, ByteOffset oOffsetArray[], ByteCount iOutputBufLen, ByteCount* oSourceRead,
	ByteCount* oUnicodeLen, UniChar oUnicodeStr[]);

extern OSStatus ConvertFromUnicodeToText(UnicodeToTextInfo iUnicodeToTextInfo, ByteCount iUnicodeLen,
	const UniChar iUnicodeStr[], OptionBits iControlFlags, ItemCount iOffsetCount, const ByteOffset iOffsetArray[],
	ItemCount* oOffsetCount, ByteOffset oOffsetArray[], ByteCount iOutputBufLen, ByteCount* oInputRead,
	ByteCount* oOutputLen, LogicalAddress oOutputStr);

extern OSStatus ConvertFromUnicodeToTextRun(UnicodeToTextRunInfo iUnicodeToTextInfo, ByteCount iUnicodeLen,
	const UniChar iUnicodeStr[], OptionBits iControlFlags, ItemCount iOffsetCount, const ByteOffset iOffsetArray[],
	ItemCount* oOffsetCount, ByteOffset oOffsetArray[], ByteCount iOutputBufLen, ByteCount* oInputRead,
	ByteCount* oOutputLen, LogicalAddress oOutputStr, ItemCount iEncodingRunBufLen, ItemCount* oEncodingRunOutLen,
	TextEncodingRun oEncodingRuns[]);

extern OSStatus ConvertFromUnicodeToScriptCodeRun(UnicodeToTextRunInfo iUnicodeToTextInfo, ByteCount iUnicodeLen,
	const UniChar iUnicodeStr[], OptionBits iControlFlags, ItemCount iOffsetCount, const ByteOffset iOffsetArray[],
	ItemCount* oOffsetCount, ByteOffset oOffsetArray[], ByteCount iOutputBufLen, ByteCount* oInputRead,
	ByteCount* oOutputLen, LogicalAddress oOutputStr, ItemCount iScriptRunBufLen, ItemCount* oScriptRunOutLen,
	ScriptCodeRun oScriptCodeRuns[]);

extern OSStatus TruncateForTextToUnicode(ConstTextToUnicodeInfo iTextToUnicodeInfo, ByteCount iSourceLen,
	ConstLogicalAddress iSourceStr, ByteCount iMaxLen, ByteCount* oTruncatedLen);
extern OSStatus TruncateForUnicodeToText(ConstUnicodeToTextInfo iUnicodeToTextInfo, ByteCount iSourceLen,
	const UniChar iSourceStr[], OptionBits iControlFlags, ByteCount iMaxLen, ByteCount* oTruncatedLen);

extern OSStatus ConvertFromPStringToUnicode(TextToUnicodeInfo iTextToUnicodeInfo, ConstStr255Param iPascalStr,
	ByteCount iOutputBufLen, ByteCount* oUnicodeLen, UniChar oUnicodeStr[]);
extern OSStatus ConvertFromUnicodeToPString(UnicodeToTextInfo iUnicodeToTextInfo, ByteCount iUnicodeLen,
	const UniChar iUnicodeStr[], Str255 oPascalStr);

extern OSStatus CountUnicodeMappings(OptionBits iFilter, ConstUnicodeMappingPtr iFindMapping, ItemCount* oActualCount);
extern OSStatus QueryUnicodeMappings(OptionBits iFilter, ConstUnicodeMappingPtr iFindMapping, ItemCount iMaxCount,
	ItemCount* oActualCount, UnicodeMapping oReturnedMappings[]);

extern OSStatus SetFallbackUnicodeToText(UnicodeToTextInfo iUnicodeToTextInfo, UnicodeToTextFallbackUPP iFallback,
	OptionBits iControlFlags, LogicalAddress iInfoPtr);
extern OSStatus SetFallbackUnicodeToTextRun(UnicodeToTextRunInfo iUnicodeToTextRunInfo, UnicodeToTextFallbackUPP iFallback,
	OptionBits iControlFlags, LogicalAddress iInfoPtr);

extern OSStatus ResetTextToUnicodeInfo(TextToUnicodeInfo ioTextToUnicodeInfo);
extern OSStatus ResetUnicodeToTextInfo(UnicodeToTextInfo ioUnicodeToTextInfo);
extern OSStatus ResetUnicodeToTextRunInfo(UnicodeToTextRunInfo ioUnicodeToTextRunInfo);

#ifdef __cplusplus
}
#endif

#endif // _UNICODECONVERTER_H
