/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef _QD_ATSUnicodeFlattening_H_
#define _QD_ATSUnicodeFlattening_H_

#include <ATS/ATSUnicode.h>

#ifndef __LP64__
#ifdef __cplusplus
extern "C" {
#endif

typedef UInt32 ATSUFlattenedDataStreamFormat;
typedef UInt32 ATSUFlattenStyleRunOptions;
typedef UInt32 ATSUUnFlattenStyleRunOptions;
enum {
	kATSUDataStreamUnicodeStyledText = 'ustl',
	kATSUFlattenOptionNoOptionsMask = 0,
	kATSUUnFlattenOptionNoOptionsMask = 0,
	kATSFlatDataUstlVersion0 = 0,
	kATSFlatDataUstlVersion1 = 1,
	kATSFlatDataUstlVersion2 = 2,
	kATSFlatDataUstlCurrentVersion = kATSFlatDataUstlVersion2,
	kATSFlattenedFontSpecifierRawNameData = 'namd'
};
typedef UInt32 ATSFlatDataFontSpeciferType;

#pragma pack(push, 2)
typedef struct ATSUStyleRunInfo {
	UniCharCount runLength;
	ItemCount styleObjectIndex;
} ATSUStyleRunInfo;
typedef struct ATSFlatDataMainHeaderBlock {
	UInt32 version;
	ByteCount sizeOfDataBlock, offsetToTextLayouts, offsetToStyleRuns, offsetToStyleList;
} ATSFlatDataMainHeaderBlock;
typedef struct ATSFlatDataTextLayoutDataHeader {
	ByteCount sizeOfLayoutData, textLayoutLength, offsetToLayoutControls, offsetToLineInfo;
} ATSFlatDataTextLayoutDataHeader;
typedef struct ATSFlatDataTextLayoutHeader {
	ItemCount numFlattenedTextLayouts;
	ATSFlatDataTextLayoutDataHeader flattenedTextLayouts[1];
} ATSFlatDataTextLayoutHeader;
typedef struct ATSFlatDataLayoutControlsDataHeader {
	ItemCount numberOfLayoutControls;
	ATSUAttributeInfo controlArray[1];
} ATSFlatDataLayoutControlsDataHeader;
typedef struct ATSFlatDataLineInfoData {
	UniCharCount lineLength;
	ItemCount numberOfLineControls;
} ATSFlatDataLineInfoData;
typedef struct ATSFlatDataLineInfoHeader {
	ItemCount numberOfLines;
	ATSFlatDataLineInfoData lineInfoArray[1];
} ATSFlatDataLineInfoHeader;
typedef struct ATSFlatDataStyleRunDataHeader {
	ItemCount numberOfStyleRuns;
	ATSUStyleRunInfo styleRunArray[1];
} ATSFlatDataStyleRunDataHeader;
typedef struct ATSFlatDataStyleListStyleDataHeader {
	ByteCount sizeOfStyleInfo;
	ItemCount numberOfSetAttributes, numberOfSetFeatures, numberOfSetVariations;
} ATSFlatDataStyleListStyleDataHeader;
typedef struct ATSFlatDataStyleListHeader {
	ItemCount numberOfStyles;
	ATSFlatDataStyleListStyleDataHeader styleDataArray[1];
} ATSFlatDataStyleListHeader;
typedef struct ATSFlatDataStyleListFeatureData {
	ATSUFontFeatureType theFeatureType;
	ATSUFontFeatureSelector theFeatureSelector;
} ATSFlatDataStyleListFeatureData;
typedef struct ATSFlatDataStyleListVariationData {
	ATSUFontVariationAxis theVariationAxis;
	ATSUFontVariationValue theVariationValue;
} ATSFlatDataStyleListVariationData;
typedef struct ATSFlatDataFontNameDataHeader {
	ATSFlatDataFontSpeciferType nameSpecifierType;
	ByteCount nameSpecifierSize;
} ATSFlatDataFontNameDataHeader;
typedef struct ATSFlatDataFontSpecRawNameData {
	FontNameCode fontNameType;
	FontPlatformCode fontNamePlatform;
	FontScriptCode fontNameScript;
	FontLanguageCode fontNameLanguage;
	ByteCount fontNameLength;
} ATSFlatDataFontSpecRawNameData;
typedef struct ATSFlatDataFontSpecRawNameDataHeader {
	ItemCount numberOfFlattenedNames;
	ATSFlatDataFontSpecRawNameData nameDataArray[1];
} ATSFlatDataFontSpecRawNameDataHeader;
#pragma pack(pop)

OSStatus ATSUFlattenStyleRunsToStream(ATSUFlattenedDataStreamFormat iStreamFormat,
		ATSUFlattenStyleRunOptions iFlattenOptions, ItemCount iNumberOfRunInfo, const ATSUStyleRunInfo iRunInfoArray[],
		ItemCount iNumberOfStyleObjects, const ATSUStyle iStyleArray[], ByteCount iStreamBufferSize,
		void *oStreamBuffer, ByteCount *oActualStreamBufferSize);
OSStatus ATSUUnflattenStyleRunsFromStream(ATSUFlattenedDataStreamFormat iStreamFormat,
		ATSUUnFlattenStyleRunOptions iUnflattenOptions, ByteCount iStreamBufferSize, const void *iStreamBuffer,
		ItemCount iNumberOfRunInfo, ItemCount iNumberOfStyleObjects, ATSUStyleRunInfo oRunInfoArray[],
		ATSUStyle oStyleArray[], ItemCount *oActualNumberOfRunInfo, ItemCount *oActualNumberOfStyleObjects);
OSStatus ATSUCopyToHandle(ATSUStyle iStyle, Handle oStyleHandle);
OSStatus ATSUPasteFromHandle(ATSUStyle iStyle, Handle iStyleHandle);

#ifdef __cplusplus
}
#endif
#endif
#endif
