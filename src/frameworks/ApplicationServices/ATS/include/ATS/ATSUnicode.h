/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// The Apple Type Services for Unicode Imaging (ATSUI) API: style objects, text layout objects, fonts and the drawing and
// measuring of text. Declared after the QuickDraw/ATSUI reference documentation ("ATSUI Reference", Carbon).

#ifndef _ATSUNICODE_H_
#define _ATSUNICODE_H_

#include <MacTypes.h>
#include <CoreServices/CoreServices.h>  /* kATSU...Err */
#include <CoreGraphics/CGAffineTransform.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct OpaqueATSUStyle *ATSUStyle;
typedef struct OpaqueATSUTextLayout *ATSUTextLayout;
typedef UInt32 ATSUAttributeTag;
typedef void *ATSUAttributeValuePtr;
typedef const void *ConstATSUAttributeValuePtr;
typedef UInt32 ATSUFontID;
typedef UInt32 FMFont;
typedef Fixed ATSUTextMeasurement;
typedef UInt32 UniCharArrayOffset;
typedef const UniChar *ConstUniCharArrayPtr;
typedef FourCharCode ATSUFontVariationAxis;
typedef Fixed ATSUFontVariationValue;
typedef UInt16 ATSUFontFallbackMethod;
typedef UInt16 ATSUFontFeatureType;
typedef UInt16 ATSUFontFeatureSelector;
typedef UInt16 ATSUStyleComparison;
enum {
	kATSUStyleUnequal = 0,
	kATSUStyleContains = 1,
	kATSUStyleEquals = 2,
	kATSUStyleContainedBy = 3,
};
typedef UInt32 FontNameCode;
typedef UInt32 FontPlatformCode;
typedef UInt32 FontScriptCode;
typedef UInt32 FontLanguageCode;

struct ATSUAttributeInfo {
	ATSUAttributeTag fTag;
	ByteCount fValueSize;
};
typedef struct ATSUAttributeInfo ATSUAttributeInfo;

struct ATSUCaret {
	Fixed fX;
	Fixed fY;
	Fixed fDeltaX;
	Fixed fDeltaY;
};
typedef struct ATSUCaret ATSUCaret;

struct ATSTrapezoid {
	FixedPoint upperLeft;
	FixedPoint upperRight;
	FixedPoint lowerRight;
	FixedPoint lowerLeft;
};
typedef struct ATSTrapezoid ATSTrapezoid;

typedef UInt16 ATSUCursorMovementType;
enum {
	kATSUByCharacter = 0,
	kATSUByTypographicCluster = 1,
	kATSUByWord = 2,
	kATSUByCharacterCluster = 3,
	kATSUByCluster = 1,
};

struct ATSURGBAlphaColor {
	float red;
	float green;
	float blue;
	float alpha;
};
typedef struct ATSURGBAlphaColor ATSURGBAlphaColor;
typedef ATSURGBAlphaColor ATSUBackgroundColor;

typedef UInt32 ATSUHighlightMethod;
enum {
	kInvertHighlighting = 0,
	kRedrawHighlighting = 1,
};

typedef UInt32 ATSUBackgroundDataType;
enum {
	kATSUBackgroundColor = 0,
	kATSUBackgroundCallback = 1,
};

union ATSUBackgroundData {
	ATSUBackgroundColor backgroundColor;
	void *backgroundUPP;
};
typedef union ATSUBackgroundData ATSUBackgroundData;

struct ATSUUnhighlightData {
	ATSUBackgroundDataType dataType;
	ATSUBackgroundData unhighlightData;
};
typedef struct ATSUUnhighlightData ATSUUnhighlightData;

enum {
	kATSUDefaultFontFallbacks = 0,
	kATSULastResortOnlyFallback = 1,
	kATSUSequentialFallbacksPreferred = 2,
	kATSUSequentialFallbacksExclusive = 3,
};

enum {
	// the tags of line and layout controls
	kATSULineWidthTag = 1L,
	kATSULineRotationTag = 2L,
	kATSULineDirectionTag = 3L,
	kATSULineJustificationFactorTag = 4L,
	kATSULineFlushFactorTag = 5L,
	kATSULineBaselineValuesTag = 6L,
	kATSULineLayoutOptionsTag = 7L,
	kATSULineAscentTag = 8L,
	kATSULineDescentTag = 9L,
	kATSULineLangRegionTag = 10L,
	kATSULineTextLocatorTag = 11L,
	kATSULineTruncationTag = 12L,
	kATSULineFontFallbacksTag = 13L,
	kATSULineDecimalTabCharacterTag = 14L,
	kATSULayoutOperationOverrideTag = 15L,
	kATSULineHighlightCGColorTag = 17L,
	kATSUMaxLineTag = 18L,
	kATSULineLanguageTag = 10L,
	kATSUCGContextTag = 32767L,
	// the tags of styles
	kATSUQDBoldfaceTag = 256L,
	kATSUQDItalicTag = 257L,
	kATSUQDUnderlineTag = 258L,
	kATSUQDCondensedTag = 259L,
	kATSUQDExtendedTag = 260L,
	kATSUFontTag = 261L,
	kATSUSizeTag = 262L,
	kATSUColorTag = 263L,
	kATSULangRegionTag = 264L,
	kATSUVerticalCharacterTag = 265L,
	kATSUImposeWidthTag = 266L,
	kATSUBeforeWithStreamShiftTag = 267L,
	kATSUAfterWithStreamShiftTag = 268L,
	kATSUCrossStreamShiftTag = 269L,
	kATSUTrackingTag = 270L,
	kATSUHangingInhibitFactorTag = 271L,
	kATSUKerningInhibitFactorTag = 272L,
	kATSUDecompositionFactorTag = 273L,
	kATSUBaselineClassTag = 274L,
	kATSUPriorityJustOverrideTag = 275L,
	kATSUNoLigatureSplitTag = 276L,
	kATSUNoCaretAngleTag = 277L,
	kATSUSuppressCrossKerningTag = 278L,
	kATSUNoOpticalAlignmentTag = 279L,
	kATSUForceHangingTag = 280L,
	kATSUNoSpecialJustificationTag = 281L,
	kATSUStyleTextLocatorTag = 282L,
	kATSUStyleRenderingOptionsTag = 283L,
	kATSUAscentTag = 284L,
	kATSUDescentTag = 285L,
	kATSULeadingTag = 286L,
	kATSUGlyphSelectorTag = 287L,
	kATSURGBAlphaColorTag = 288L,
	kATSUFontMatrixTag = 289L,
	kATSUStyleUnderlineCountOptionTag = 290L,
	kATSUStyleUnderlineColorOptionTag = 291L,
	kATSUStyleStrikeThroughTag = 292L,
	kATSUStyleStrikeThroughCountOptionTag = 293L,
	kATSUStyleStrikeThroughColorOptionTag = 294L,
	kATSUStyleDropShadowTag = 295L,
	kATSUStyleDropShadowBlurOptionTag = 296L,
	kATSUStyleDropShadowOffsetOptionTag = 297L,
	kATSUStyleDropShadowColorOptionTag = 298L,
	kATSUMaxStyleTag = 299L,
	kATSULanguageTag = 264L,
	kATSUMaxATSUITagValue = 65535L
};

enum {
	kATSUFromTextBeginning = 0xFFFFFFFFUL,
	kATSUClearAll = 0xFFFFFFFFUL,
	kATSUToTextEnd = 0xFFFFFFFFUL,
	kATSUUseGrafPortPenLoc = 0xFFFFFFFFUL,
	kATSUInvalidFontID = 0,
	kATSUNoSelector = 0x0000FFFF,
	kATSUUseLineControlWidth = 0x7FFFFFFF
};

enum {
	kATSULeftToRightBaseDirection = 0,
	kATSURightToLeftBaseDirection = 1
};

// Flush and justification factors are Fract values (2.30 fixed point)
enum {
	kATSUStartAlignment = 0x00000000,
	kATSUEndAlignment = 0x40000000,
	kATSUCenterAlignment = 0x20000000,
	kATSUNoJustification = 0x00000000,
	kATSUFullJustification = 0x40000000
};

enum {
	kFontCopyrightName = 0,
	kFontFamilyName = 1,
	kFontStyleName = 2,
	kFontUniqueName = 3,
	kFontFullName = 4,
	kFontVersionName = 5,
	kFontPostscriptName = 6,
	kFontNoNameCode = 0xFFFFFFFFUL,
	kFontUnicodePlatform = 0,
	kFontMacintoshPlatform = 1,
	kFontMicrosoftPlatform = 3,
	kFontNoPlatformCode = 0xFFFFFFFFUL,
	kFontNoScriptCode = 0xFFFFFFFFUL,
	kFontNoLanguageCode = 0xFFFFFFFFUL,
	kFontRomanScript = 0,
	kFontEnglishLanguage = 0
};

// ---------------------------------------------------------------- styles
OSStatus ATSUCreateStyle(ATSUStyle *oStyle);
OSStatus ATSUCreateAndCopyStyle(ATSUStyle iStyle, ATSUStyle *oStyle);
OSStatus ATSUDisposeStyle(ATSUStyle iStyle);
OSStatus ATSUClearStyle(ATSUStyle iStyle);
OSStatus ATSUSetAttributes(ATSUStyle iStyle, ItemCount iAttributeCount, const ATSUAttributeTag iTag[],
		const ByteCount iValueSize[], const ATSUAttributeValuePtr iValue[]);
OSStatus ATSUGetAttribute(ATSUStyle iStyle, ATSUAttributeTag iTag, ByteCount iExpectedValueSize,
		ATSUAttributeValuePtr oValue, ByteCount *oActualValueSize);
OSStatus ATSUClearAttributes(ATSUStyle iStyle, ItemCount iTagCount, const ATSUAttributeTag iTag[]);
OSStatus ATSUGetAllAttributes(ATSUStyle iStyle, ATSUAttributeInfo oAttributeInfoArray[], ItemCount iTagValuePairArraySize,
		ItemCount *oTagValuePairCount);
OSStatus ATSUCopyAttributes(ATSUStyle iSourceStyle, ATSUStyle iDestinationStyle);
OSStatus ATSUOverwriteAttributes(ATSUStyle iSourceStyle, ATSUStyle iDestinationStyle);
OSStatus ATSUUnderwriteAttributes(ATSUStyle iSourceStyle, ATSUStyle iDestinationStyle);
OSStatus ATSUCompareStyles(ATSUStyle iFirstStyle, ATSUStyle iSecondStyle, ATSUStyleComparison *oComparison);
OSStatus ATSUSetFontFeatures(ATSUStyle iStyle, ItemCount iFeatureCount, const ATSUFontFeatureType iType[],
		const ATSUFontFeatureSelector iSelector[]);
OSStatus ATSUGetFontFeature(ATSUStyle iStyle, ItemCount iFeatureIndex, ATSUFontFeatureType *oFeatureType,
		ATSUFontFeatureSelector *oFeatureSelector);
OSStatus ATSUGetAllFontFeatures(ATSUStyle iStyle, ItemCount iMaximumFeatureCount, ATSUFontFeatureType oFeatureType[],
		ATSUFontFeatureSelector oFeatureSelector[], ItemCount *oActualFeatureCount);
OSStatus ATSUClearFontFeatures(ATSUStyle iStyle, ItemCount iFeatureCount, const ATSUFontFeatureType iType[],
		const ATSUFontFeatureSelector iSelector[]);
OSStatus ATSUSetVariations(ATSUStyle iStyle, ItemCount iVariationCount, const ATSUFontVariationAxis iAxes[],
		const ATSUFontVariationValue iValue[]);
OSStatus ATSUClearFontVariations(ATSUStyle iStyle, ItemCount iAxisCount, const ATSUFontVariationAxis iAxes[]);
OSStatus ATSUGetAllFontVariations(ATSUStyle iStyle, ItemCount iVariationCount, ATSUFontVariationAxis oVariationAxes[],
		ATSUFontVariationValue oVariationValues[], ItemCount *oActualVariationCount);
OSStatus ATSUGetFontVariationValue(ATSUStyle iStyle, ATSUFontVariationAxis iFontVariationAxis, ATSUFontVariationValue *oFontVariationValue);

// ---------------------------------------------------------------- text layout objects
OSStatus ATSUCreateTextLayout(ATSUTextLayout *oTextLayout);
OSStatus ATSUCreateTextLayoutWithTextPtr(ConstUniCharArrayPtr iText, UniCharArrayOffset iTextOffset, UniCharCount iTextLength,
		UniCharCount iTextTotalLength, ItemCount iNumberOfRuns, const UniCharCount iRunLengths[], ATSUStyle iStyles[],
		ATSUTextLayout *oTextLayout);
OSStatus ATSUCreateAndCopyTextLayout(ATSUTextLayout iTextLayout, ATSUTextLayout *oTextLayout);
OSStatus ATSUDisposeTextLayout(ATSUTextLayout iTextLayout);
OSStatus ATSUSetTextPointerLocation(ATSUTextLayout iTextLayout, ConstUniCharArrayPtr iText, UniCharArrayOffset iTextOffset,
		UniCharCount iTextLength, UniCharCount iTextTotalLength);
OSStatus ATSUGetTextLocation(ATSUTextLayout iTextLayout, void **oText, Boolean *oTextIsStoredInHandle,
		UniCharArrayOffset *oOffset, UniCharCount *oTextLength, UniCharCount *oTextTotalLength);
OSStatus ATSUTextInserted(ATSUTextLayout iTextLayout, UniCharArrayOffset iInsertionLocation, UniCharCount iInsertionLength);
OSStatus ATSUTextDeleted(ATSUTextLayout iTextLayout, UniCharArrayOffset iDeletionLocation, UniCharCount iDeletionLength);
OSStatus ATSUTextMoved(ATSUTextLayout iTextLayout, ConstUniCharArrayPtr iNewLocation);
OSStatus ATSUSetRunStyle(ATSUTextLayout iTextLayout, ATSUStyle iStyle, UniCharArrayOffset iRunStart, UniCharCount iRunLength);
OSStatus ATSUGetRunStyle(ATSUTextLayout iTextLayout, UniCharArrayOffset iOffset, ATSUStyle *oStyle,
		UniCharArrayOffset *oRunStart, UniCharCount *oRunLength);
OSStatus ATSUSetLayoutControls(ATSUTextLayout iTextLayout, ItemCount iAttributeCount, const ATSUAttributeTag iTag[],
		const ByteCount iValueSize[], const ATSUAttributeValuePtr iValue[]);
OSStatus ATSUGetLayoutControl(ATSUTextLayout iTextLayout, ATSUAttributeTag iTag, ByteCount iExpectedValueSize,
		ATSUAttributeValuePtr oValue, ByteCount *oActualValueSize);
OSStatus ATSUCopyLayoutControls(ATSUTextLayout iSourceTextLayout, ATSUTextLayout iDestTextLayout);
OSStatus ATSUSetLineControls(ATSUTextLayout iTextLayout, UniCharArrayOffset iLineStart, ItemCount iAttributeCount,
		const ATSUAttributeTag iTag[], const ByteCount iValueSize[], const ATSUAttributeValuePtr iValue[]);
OSStatus ATSUGetLineControl(ATSUTextLayout iTextLayout, UniCharArrayOffset iLineStart, ATSUAttributeTag iTag,
		ByteCount iExpectedValueSize, ATSUAttributeValuePtr oValue, ByteCount *oActualValueSize);
OSStatus ATSUCopyLineControls(ATSUTextLayout iSourceTextLayout, UniCharArrayOffset iSourceLineStart,
		ATSUTextLayout iDestTextLayout, UniCharArrayOffset iDestLineStart);
OSStatus ATSUSetTransientFontMatching(ATSUTextLayout iTextLayout, Boolean iTransientFontMatching);
OSStatus ATSUSetFontFallbacks(ItemCount iFontFallbacksCount, const ATSUFontID iFontIDs[], ATSUFontFallbackMethod iFontFallbackMethod);
OSStatus ATSUGetFontFallbacks(ItemCount iMaxFontFallbacksCount, ATSUFontID oFontIDs[], ATSUFontFallbackMethod *oFontFallbackMethod,
		ItemCount *oActualFallbacksCount);
OSStatus ATSUMatchFontsToText(ATSUTextLayout iTextLayout, UniCharArrayOffset iTextStart, UniCharCount iTextLength,
		ATSUFontID *oFontID, UniCharArrayOffset *oChangedOffset, UniCharCount *oChangedLength);

// ---------------------------------------------------------------- breaking, drawing and measuring
OSStatus ATSUBreakLine(ATSUTextLayout iTextLayout, UniCharArrayOffset iLineStart, ATSUTextMeasurement iLineWidth,
		Boolean iUseAsSoftLineBreak, UniCharArrayOffset *oLineBreak);
OSStatus ATSUSetSoftLineBreak(ATSUTextLayout iTextLayout, UniCharArrayOffset iLineBreak);
OSStatus ATSUGetSoftLineBreaks(ATSUTextLayout iTextLayout, UniCharArrayOffset iRangeStart, UniCharCount iRangeLength,
		ItemCount iMaximumBreaks, UniCharArrayOffset oBreaks[], ItemCount *oBreakCount);
OSStatus ATSUClearSoftLineBreaks(ATSUTextLayout iTextLayout, UniCharArrayOffset iRangeStart, UniCharCount iRangeLength);
OSStatus ATSUDrawText(ATSUTextLayout iTextLayout, UniCharArrayOffset iLineOffset, UniCharCount iLineLength,
		ATSUTextMeasurement iLocationX, ATSUTextMeasurement iLocationY);
OSStatus ATSUMeasureTextImage(ATSUTextLayout iTextLayout, UniCharArrayOffset iLineOffset, UniCharCount iLineLength,
		ATSUTextMeasurement iLocationX, ATSUTextMeasurement iLocationY, Rect *oTextImageRect);
OSStatus ATSUGetUnjustifiedBounds(ATSUTextLayout iTextLayout, UniCharArrayOffset iLineStart, UniCharCount iLineLength,
		ATSUTextMeasurement *oTextBefore, ATSUTextMeasurement *oTextAfter, ATSUTextMeasurement *oAscent,
		ATSUTextMeasurement *oDescent);
OSStatus ATSUGetGlyphBounds(ATSUTextLayout iTextLayout, ATSUTextMeasurement iTextBasePointX, ATSUTextMeasurement iTextBasePointY,
		UniCharArrayOffset iBoundsCharStart, UniCharCount iBoundsCharLength, UInt16 iTypeOfBounds, ItemCount iMaxNumberOfBounds,
		ATSTrapezoid oGlyphBounds[], ItemCount *oActualNumberOfBounds);
OSStatus ATSUOffsetToPosition(ATSUTextLayout iTextLayout, UniCharArrayOffset iOffset, Boolean iIsLeading, ATSUCaret *oMainCaret,
		ATSUCaret *oSecondCaret, Boolean *oCaretIsSplit);
OSStatus ATSUPositionToOffset(ATSUTextLayout iTextLayout, ATSUTextMeasurement iLocationX, ATSUTextMeasurement iLocationY,
		UniCharArrayOffset *ioPrimaryOffset, Boolean *oIsLeading, UniCharArrayOffset *oSecondaryOffset);

OSStatus ATSUBatchBreakLines(ATSUTextLayout iTextLayout, UniCharArrayOffset iRangeStart, UniCharCount iRangeLength,
		ATSUTextMeasurement iLineWidth, ItemCount *oBreakCount);

// ---------------------------------------------------------------- object state
OSStatus ATSUSetStyleRefCon(ATSUStyle iStyle, URefCon iRefCon);
OSStatus ATSUGetStyleRefCon(ATSUStyle iStyle, URefCon *oRefCon);
OSStatus ATSUStyleIsEmpty(ATSUStyle iStyle, Boolean *oIsClear);
OSStatus ATSUSetTextLayoutRefCon(ATSUTextLayout iTextLayout, URefCon iRefCon);
OSStatus ATSUGetTextLayoutRefCon(ATSUTextLayout iTextLayout, URefCon *oRefCon);
OSStatus ATSUGetTransientFontMatching(ATSUTextLayout iTextLayout, Boolean *oTransientFontMatching);
OSStatus ATSUClearLayoutCache(ATSUTextLayout iTextLayout, UniCharArrayOffset iLineStart);
OSStatus ATSUClearLayoutControls(ATSUTextLayout iTextLayout, ItemCount iTagCount, const ATSUAttributeTag iTag[]);
OSStatus ATSUClearLineControls(ATSUTextLayout iTextLayout, UniCharArrayOffset iLineStart, ItemCount iTagCount,
		const ATSUAttributeTag iTag[]);
OSStatus ATSUGetAllLayoutControls(ATSUTextLayout iTextLayout, ATSUAttributeInfo oAttributeInfoArray[],
		ItemCount iTagValuePairArraySize, ItemCount *oTagValuePairCount);
OSStatus ATSUGetAllLineControls(ATSUTextLayout iTextLayout, UniCharArrayOffset iLineStart, ATSUAttributeInfo oAttributeInfoArray[],
		ItemCount iTagValuePairArraySize, ItemCount *oTagValuePairCount);
OSStatus ATSUGetContinuousAttributes(ATSUTextLayout iTextLayout, UniCharArrayOffset iOffset, UniCharCount iLength,
		ATSUStyle oStyle);

// ---------------------------------------------------------------- cursor movement
OSStatus ATSUNextCursorPosition(ATSUTextLayout iTextLayout, UniCharArrayOffset iOldOffset, ATSUCursorMovementType iMovementType,
		UniCharArrayOffset *oNewOffset);
OSStatus ATSUPreviousCursorPosition(ATSUTextLayout iTextLayout, UniCharArrayOffset iOldOffset,
		ATSUCursorMovementType iMovementType, UniCharArrayOffset *oNewOffset);
OSStatus ATSURightwardCursorPosition(ATSUTextLayout iTextLayout, UniCharArrayOffset iOldOffset,
		ATSUCursorMovementType iMovementType, UniCharArrayOffset *oNewOffset);
OSStatus ATSULeftwardCursorPosition(ATSUTextLayout iTextLayout, UniCharArrayOffset iOldOffset,
		ATSUCursorMovementType iMovementType, UniCharArrayOffset *oNewOffset);
OSStatus ATSUOffsetToCursorPosition(ATSUTextLayout iTextLayout, UniCharArrayOffset iOffset, Boolean iIsLeading,
		ATSUCursorMovementType iMovementType, ATSUCaret *oMainCaret, ATSUCaret *oSecondCaret, Boolean *oCaretIsSplit);
OSStatus ATSUPositionToCursorOffset(ATSUTextLayout iTextLayout, ATSUTextMeasurement iLocationX, ATSUTextMeasurement iLocationY,
		ATSUCursorMovementType iMovementType, UniCharArrayOffset *ioPrimaryOffset, Boolean *oIsLeading,
		UniCharArrayOffset *oSecondaryOffset);

#ifndef __LP64__
// ---------------------------------------------------------------- highlighting
typedef struct MacRegion **RgnHandle;  // as in QD/QD.h, which includes this header by way of ATS.h

OSStatus ATSUGetTextHighlight(ATSUTextLayout iTextLayout, ATSUTextMeasurement iTextBasePointX,
		ATSUTextMeasurement iTextBasePointY, UniCharArrayOffset iHighlightStart, UniCharCount iHighlightLength,
		RgnHandle oHighlightRegion);
OSStatus ATSUHighlightText(ATSUTextLayout iTextLayout, ATSUTextMeasurement iTextBasePointX, ATSUTextMeasurement iTextBasePointY,
		UniCharArrayOffset iHighlightStart, UniCharCount iHighlightLength);
OSStatus ATSUUnhighlightText(ATSUTextLayout iTextLayout, ATSUTextMeasurement iTextBasePointX,
		ATSUTextMeasurement iTextBasePointY, UniCharArrayOffset iHighlightStart, UniCharCount iHighlightLength);
OSStatus ATSUHighlightInactiveText(ATSUTextLayout iTextLayout, ATSUTextMeasurement iTextBasePointX,
		ATSUTextMeasurement iTextBasePointY, UniCharArrayOffset iHighlightStart, UniCharCount iHighlightLength);
OSStatus ATSUSetHighlightingMethod(ATSUTextLayout iTextLayout, ATSUHighlightMethod iMethod,
		const ATSUUnhighlightData *iUnhighlightData);
#endif

// ---------------------------------------------------------------- fonts
OSStatus ATSUFontCount(ItemCount *oFontCount);
OSStatus ATSUGetFontIDs(ATSUFontID oFontIDs[], ItemCount iArraySize, ItemCount *oFontCount);
OSStatus ATSUCountFontNames(ATSUFontID iFontID, ItemCount *oFontNameCount);
OSStatus ATSUGetIndFontName(ATSUFontID iFontID, ItemCount iFontNameIndex, ByteCount iMaximumNameLength, Ptr oName,
		ByteCount *oActualNameLength, FontNameCode *oFontNameCode, FontPlatformCode *oFontNamePlatform,
		FontScriptCode *oFontNameScript, FontLanguageCode *oFontNameLanguage);
OSStatus ATSUFindFontName(ATSUFontID iFontID, FontNameCode iFontNameType, FontPlatformCode iFontNamePlatform,
		FontScriptCode iFontNameScript, FontLanguageCode iFontNameLanguage, ByteCount iMaximumNameLength, Ptr oName,
		ByteCount *oActualNameLength, ItemCount *oFontNameIndex);
OSStatus ATSUFindFontFromName(const void *iName, ByteCount iNameLength, FontNameCode iFontNameCode,
		FontPlatformCode iFontNamePlatform, FontScriptCode iFontNameScript, FontLanguageCode iFontNameLanguage,
		ATSUFontID *oFontID);
OSStatus ATSUCountFontInstances(ATSUFontID iFontID, ItemCount *oInstances);
OSStatus ATSUGetFontInstance(ATSUFontID iFontID, ItemCount iFontInstanceIndex, ItemCount iMaximumVariations,
		ATSUFontVariationAxis oAxes[], ATSUFontVariationValue oValues[], ItemCount *oActualVariationCount);
OSStatus ATSUGetFontInstanceNameCode(ATSUFontID iFontID, ItemCount iInstanceIndex, FontNameCode *oNameCode);
OSStatus ATSUCountFontFeatureTypes(ATSUFontID iFontID, ItemCount *oTypeCount);
OSStatus ATSUGetFontFeatureTypes(ATSUFontID iFontID, ItemCount iMaximumTypes, ATSUFontFeatureType oTypes[],
		ItemCount *oActualTypeCount);
OSStatus ATSUCountFontFeatureSelectors(ATSUFontID iFontID, ATSUFontFeatureType iType, ItemCount *oSelectorCount);
OSStatus ATSUGetFontFeatureSelectors(ATSUFontID iFontID, ATSUFontFeatureType iType, ItemCount iMaximumSelectors,
		ATSUFontFeatureSelector oSelectors[], Boolean oSelectorIsOnByDefault[], ItemCount *oActualSelectorCount,
		Boolean *oIsMutuallyExclusive);
OSStatus ATSUGetFontFeatureNameCode(ATSUFontID iFontID, ATSUFontFeatureType iType, ATSUFontFeatureSelector iSelector,
		FontNameCode *oNameCode);
OSStatus ATSUCountFontVariations(ATSUFontID iFontID, ItemCount *oVariationCount);
OSStatus ATSUGetIndFontVariation(ATSUFontID iFontID, ItemCount iVariationIndex, ATSUFontVariationAxis *oATSUFontVariationAxis,
		ATSUFontVariationValue *oMinimumValue, ATSUFontVariationValue *oMaximumValue, ATSUFontVariationValue *oDefaultValue);
#ifndef __LP64__
OSStatus ATSUFONDtoFontID(short iFONDNumber, Style iFONDStyle, ATSUFontID *oFontID);
OSStatus ATSUFontIDtoFOND(ATSUFontID iFontID, short *oFONDNumber, Style *oFONDStyle);
/* Font Manager: the font that a family number and a style make, and the other way */
OSStatus FMGetFontFromFontFamilyInstance(SInt16 iFontFamily, SInt16 iStyle, FMFont *oFont, SInt16 *oIntrinsicStyle);
OSStatus FMGetFontFamilyInstanceFromFont(FMFont iFont, SInt16 *oFontFamily, SInt16 *oStyle);
#endif

#ifdef __cplusplus
}
#endif

#endif
