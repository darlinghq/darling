/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef _ColorSyncLegacy_CMApplication_H_
#define _ColorSyncLegacy_CMApplication_H_

#include <ColorSyncLegacy/ColorSyncLegacy.h>

#ifndef __LP64__
#ifdef __cplusplus
extern "C" {
#endif

#pragma pack(push, 2)
typedef struct CMDateTime {
	UInt16 year, month, dayOfTheMonth, hours, minutes, seconds;
} CMDateTime;
typedef struct CM2Header {
	UInt32 size;
	OSType CMMType;
	UInt32 profileVersion;
	OSType profileClass, dataColorSpace, profileConnectionSpace;
	CMDateTime dateTime;
	OSType CS2profileSignature, platform;
	UInt32 flags;
	OSType deviceManufacturer;
	UInt32 deviceModel, deviceAttributes[2], renderingIntent;
	CMFixedXYZColor white;
	OSType creator;
	char reserved[44];
} CM2Header;
typedef struct CMProfileIdentifier {
	CM2Header profileHeader;
	CMDateTime calibrationDate;
	UInt32 ASCIIProfileDescriptionLen;
	char ASCIIProfileDescription[1];
} CMProfileIdentifier, *CMProfileIdentifierPtr;
typedef struct CMMInfoRecord {
	OSType CMMType;
	long CMMVersion;
} CMMInfoRecord;
typedef struct CMCWInfoRecord {
	UInt32 cmmCount;
	CMMInfoRecord cmmInfo[2];
} CMCWInfoRecord;

typedef struct CMRGBColor { UInt16 red, green, blue; } CMRGBColor;
typedef struct CMCMYKColor { UInt16 cyan, magenta, yellow, black; } CMCMYKColor;
typedef struct CMCMYColor { UInt16 cyan, magenta, yellow; } CMCMYColor;
typedef struct CMHLSColor { UInt16 hue, lightness, saturation; } CMHLSColor;
typedef struct CMHSVColor { UInt16 hue, saturation, value; } CMHSVColor;
typedef struct CMLabColor { UInt16 L, a, b; } CMLabColor;
typedef struct CMLuvColor { UInt16 L, u, v; } CMLuvColor;
typedef struct CMYxyColor { UInt16 capY, x, y; } CMYxyColor;
typedef struct CMGrayColor { UInt16 gray; } CMGrayColor;
typedef struct CMMultichannel5Color {
	UInt8 components[5];
#ifndef __LP64__
	UInt8 padding; // the 32-bit records have even sizes
#endif
} CMMultichannel5Color;
typedef struct CMMultichannel6Color { UInt8 components[6]; } CMMultichannel6Color;
typedef struct CMMultichannel7Color {
	UInt8 components[7];
#ifndef __LP64__
	UInt8 padding; // the 32-bit records have even sizes
#endif
} CMMultichannel7Color;
typedef struct CMMultichannel8Color { UInt8 components[8]; } CMMultichannel8Color;
typedef struct CMNamedColor { UInt32 namedColorIndex; } CMNamedColor;
typedef union CMColor {
	CMRGBColor rgb;
	CMHSVColor hsv;
	CMHLSColor hls;
	CMXYZColor XYZ;
	CMLabColor Lab;
	CMLuvColor Luv;
	CMYxyColor Yxy;
	CMCMYKColor cmyk;
	CMCMYColor cmy;
	CMGrayColor gray;
	CMMultichannel5Color mc5;
	CMMultichannel6Color mc6;
	CMMultichannel7Color mc7;
	CMMultichannel8Color mc8;
	CMNamedColor namedColor;
} CMColor;

typedef struct CMConcatProfileSet {
	UInt16 keyIndex, count;
	CMProfileRef profileSet[1];
} CMConcatProfileSet;
typedef struct NCMConcatProfileSpec {
	UInt32 renderingIntent, transformTag;
	CMProfileRef profile;
} NCMConcatProfileSpec;
typedef struct NCMConcatProfileSet {
	OSType cmm;
	UInt32 flags, flagsMask, profileCount;
	NCMConcatProfileSpec profileSpecs[1];
} NCMConcatProfileSet;

typedef UInt32 CMBitmapColorSpace;
typedef struct CMBitmap {
	char *image;
	long width, height, rowBytes, pixelSize;
	CMBitmapColorSpace space;
	long user1, user2;
} CMBitmap;
#pragma pack(pop)

enum {
	kDefaultCMMSignature = 'appl',
	cmInputUse = 'inpt', cmOutputUse = 'outp', cmDisplayUse = 'dply', cmProofUse = 'pruf',
	cmBeginProfile = 220, cmEndProfile, cmEnableMatching, cmDisableMatching, cmComment,
	cmBeginProfileSel = 0, cmContinueProfileSel, cmEndProfileSel, cmProfileIdentifierSel,
	cmEmbedWholeProfile = 0, cmEmbedProfileIdentifier = 1,
	cmRGBData = 'RGB ', cmGrayData = 'GRAY', cmCMYKData = 'CMYK', cmXYZData = 'XYZ ',
	cmLabData = 'Lab ', cmLuvData = 'Luv ', cmHSVData = 'HSV ', cmHLSData = 'HLS ',
	cmYxyData = 'Yxy '
};
enum {
	kNoTransform, kUseAtoB, kUseBtoA, kUseBtoB,
	kDeviceToPCS = kUseAtoB, kPCSToDevice = kUseBtoA, kPCSToPCS = kUseBtoB
};
#define kUseProfileIntent ((UInt32) 0xffffffffu)

enum {
	cmColorSpaceSpaceMask = 0x3f,
	cmColorSpacePremulAlphaMask = 0x40,
	cmColorSpaceAlphaMask = 0x80,
	cmColorSpaceSpaceAndAlphaMask = 0xff,
	cmColorSpacePackingMask = 0xff00,
	cmColorSpaceEncodingMask = 0xf0000,
	cmAlphaFirstPacking = 0x1000,
	cmLittleEndianPacking = 0x4000,
	cmReverseChannelPacking = 0x8000,
	cmNoColorPacking = 0,
	cmWord5ColorPacking = 0x500,
	cmWord565ColorPacking = 0x600,
	cm32_8ColorPacking = 0x800,
	cmOneBitDirectPacking = 0xb00,
	cm8_8ColorPacking = 0x2800,
	cm16_8ColorPacking = 0x2000,
	cm24_8ColorPacking = 0x2100,
	cm48_16ColorPacking = 0x2900,
	cm64_16ColorPacking = 0x2a00,
	cmRGBSpace = 1, cmCMYKSpace = 2, cmHSVSpace = 3, cmHLSSpace = 4,
	cmYXYSpace = 5, cmXYZSpace = 6, cmLUVSpace = 7, cmLABSpace = 8,
	cmGraySpace = 10, cmGamutResultSpace = 12,
	cmGray8Space = cmGraySpace + cm8_8ColorPacking,
	cmGray16Space = cmGraySpace,
	cmRGB16Space = cmRGBSpace + cmWord5ColorPacking,
	cmRGB16LSpace = cmRGB16Space + cmLittleEndianPacking,
	cmRGB565Space = cmRGBSpace + cmWord565ColorPacking,
	cmRGB24Space = cmRGBSpace + cm24_8ColorPacking,
	cmRGB32Space = cmRGBSpace + cm32_8ColorPacking,
	cmRGB48Space = cmRGBSpace + cm48_16ColorPacking,
	cmARGB32Space = cmRGB32Space + cmColorSpaceAlphaMask + cmAlphaFirstPacking,
	cmRGBA32Space = cmRGB32Space + cmColorSpaceAlphaMask,
	cmARGB32PmulSpace = cmARGB32Space + cmColorSpacePremulAlphaMask,
	cmRGBA32PmulSpace = cmRGBA32Space + cmColorSpacePremulAlphaMask,
	cmGamutResult1Space = cmGamutResultSpace + cmOneBitDirectPacking
};

CMError NCWNewColorWorld(CMWorldRef *cw, CMProfileRef src, CMProfileRef dst);
CMError CWConcatColorWorld(CMWorldRef *cw, NCMConcatProfileSet *set, CMConcatCallBackUPP proc, void *refCon);
void CWDisposeColorWorld(CMWorldRef cw);
CMError CWMatchColors(CMWorldRef cw, CMColor *colors, UInt32 count);
CMError CWCheckColors(CMWorldRef cw, CMColor *colors, UInt32 count, UInt8 *result);
CMError CWMatchBitmap(CMWorldRef cw, const CMBitmap *bitmap, CMBitmapCallBackUPP progressProc, void *refCon, CMBitmap *matchedBitmap);
CMError CWCheckBitmap(CMWorldRef cw, const CMBitmap *bitmap, CMBitmapCallBackUPP progressProc, void *refCon, CMBitmap *resultBitmap);
CMError CMGetDefaultProfileByUse(OSType use, CMProfileRef *prof);
CMError CMGetDefaultProfileBySpace(OSType dataColorSpace, CMProfileRef *prof);
CMError CMGetSystemProfile(CMProfileRef *prof);
CMError NCMUnflattenProfile(CMProfileLocation *targetLocation, CMFlattenUPP proc, void *refCon, Boolean *preferredCMMnotfound);
CMError CMGetCWInfo(CMWorldRef cw, CMCWInfoRecord *info);
CMError NCMSetSystemProfile(const CMProfileLocation *profLoc);
CMError CMSetDefaultProfileBySpace(OSType dataColorSpace, CMProfileRef prof);
CMError CMSetDefaultProfileByUse(OSType use, CMProfileRef prof);
CMError CMGetColorSyncFolderSpec(short vRefNum, Boolean createFolder, short *foundVRefNum, long *foundDirID);
CMError CMUpdateProfileSearch(CMProfileSearchRef search, void *refCon, UInt32 *count);
CMError CMSearchGetIndProfileFileSpec(CMProfileSearchRef search, UInt32 index, FSSpec *profileFile);
CMError CMCreateProfileIdentifier(CMProfileRef prof, CMProfileIdentifierPtr ident, UInt32 *size);
CMError CMProfileIdentifierFolderSearch(CMProfileIdentifierPtr ident, UInt32 *matchedCount, CMProfileSearchRef *searchResult);
CMError CMProfileIdentifierListSearch(CMProfileIdentifierPtr ident, CMProfileRef *profileList, UInt32 listSize, UInt32 *matchedCount, CMProfileRef *matchedList);
CMError CMGetPreferredCMM(OSType *cmmType, Boolean *preferredCMMnotfound);
CMError CMConvertXYZToLab(const CMColor *src, const CMXYZColor *white, CMColor *dst, UInt32 count);
CMError CMConvertLabToXYZ(const CMColor *src, const CMXYZColor *white, CMColor *dst, UInt32 count);
CMError CMConvertXYZToLuv(const CMColor *src, const CMXYZColor *white, CMColor *dst, UInt32 count);
CMError CMConvertLuvToXYZ(const CMColor *src, const CMXYZColor *white, CMColor *dst, UInt32 count);
CMError CMConvertXYZToYxy(const CMColor *src, CMColor *dst, UInt32 count);
CMError CMConvertYxyToXYZ(const CMColor *src, CMColor *dst, UInt32 count);
CMError CMConvertRGBToHLS(const CMColor *src, CMColor *dst, UInt32 count);
CMError CMConvertHLSToRGB(const CMColor *src, CMColor *dst, UInt32 count);
CMError CMConvertRGBToHSV(const CMColor *src, CMColor *dst, UInt32 count);
CMError CMConvertHSVToRGB(const CMColor *src, CMColor *dst, UInt32 count);
CMError CMConvertRGBToGray(const CMColor *src, CMColor *dst, UInt32 count);
CMError CMConvertXYZToFixedXYZ(const CMXYZColor *src, CMFixedXYZColor *dst, UInt32 count);
CMError CMConvertFixedXYZToXYZ(const CMFixedXYZColor *src, CMXYZColor *dst, UInt32 count);
CMError CMConvertXYZToXYZ(const CMColor *src, const CMXYZColor *srcIlluminant, CMColor *dst, const CMXYZColor *dstIlluminant, CMChromaticAdaptation method, UInt32 count);

#ifdef __cplusplus
}
#endif
#endif
#endif
