/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef _QD_FontSync_H_
#define _QD_FontSync_H_

#include <QD/Fonts.h>
#include <ATS/ATSUnicode.h>
#include <CarbonCore/Files.h>

#ifndef __LP64__
#ifdef __cplusplus
extern "C" {
#endif

typedef UInt32 FNSMatchOptions;
enum {
	kFNSMatchNames = 1u << 0,
	kFNSMatchTechnology = 1u << 1,
	kFNSMatchGlyphs = 1u << 2,
	kFNSMatchEncodings = 1u << 3,
	kFNSMatchQDMetrics = 1u << 4,
	kFNSMatchATSUMetrics = 1u << 5,
	kFNSMatchKerning = 1u << 6,
	kFNSMatchWSLayout = 1u << 7,
	kFNSMatchAATLayout = 1u << 8,
	kFNSMatchPrintEncoding = 1u << 9,
	kFNSMatchDefaults = 0
};
#define kFNSMissingDataNoMatch ((FNSMatchOptions) 0x80000000u)
#define kFNSMatchAll ((FNSMatchOptions) 0xffffffffu)

typedef UInt32 FNSObjectVersion;
typedef UInt32 FNSFeatureFlags;
enum {
	kFNSVersionDontCare = 0,
	kFNSCurSysInfoVersion = 1,
	kFNSCreatorDefault = 0,
	kFNSProfileFileType = 'fnsp'
};

typedef struct FNSSysInfo {
	FNSObjectVersion iSysInfoVersion;
	FNSFeatureFlags oFeatures;
	FNSObjectVersion oCurRefVersion;
	FNSObjectVersion oMinRefVersion;
	FNSObjectVersion oCurProfileVersion;
	FNSObjectVersion oMinProfileVersion;
	UInt16 oFontSyncVersion;
} FNSSysInfo;

typedef struct OpaqueFNSFontReference *FNSFontReference;
typedef struct OpaqueFNSFontProfile *FNSFontProfile;

FNSMatchOptions FNSMatchDefaultsGet(void);
void FNSSysInfoGet(FNSSysInfo *ioInfo);
OSStatus FNSReferenceGetVersion(FNSFontReference iReference, FNSObjectVersion *oVersion);
OSStatus FNSReferenceDispose(FNSFontReference iReference);
OSStatus FNSReferenceMatch(FNSFontReference iReference1, FNSFontReference iReference2, FNSMatchOptions iOptions, FNSMatchOptions *oFailedMatchOptions);
OSStatus FNSReferenceFlattenedSize(FNSFontReference iReference, ByteCount *oFlattenedSize);
OSStatus FNSReferenceFlatten(FNSFontReference iReference, void *oFlatReference, ByteCount *oFlattenedSize);
OSStatus FNSReferenceUnflatten(const void *iFlatReference, ByteCount iFlattenedSize, FNSFontReference *oReference);
OSStatus FNSProfileCreate(const FSSpec *iFile, FourCharCode iCreator, ItemCount iEstNumRefs, FNSObjectVersion iDesiredVersion, FNSFontProfile *oProfile);
OSStatus FNSProfileOpen(const FSSpec *iFile, Boolean iOpenForWrite, FNSFontProfile *oProfile);
OSStatus FNSProfileCreateWithFSRef(const FSRef *iParentDirectory, UniCharCount iNameLength, const UniChar *iName, FourCharCode iCreator, ItemCount iEstNumRefs, FNSObjectVersion iDesiredVersion, FNSFontProfile *oProfile);
OSStatus FNSProfileOpenWithFSRef(const FSRef *iFile, Boolean iOpenForWrite, FNSFontProfile *oProfile);
OSStatus FNSProfileGetVersion(FNSFontProfile iProfile, FNSObjectVersion *oVersion);
OSStatus FNSProfileCompact(FNSFontProfile iProfile);
OSStatus FNSProfileClose(FNSFontProfile iProfile);
OSStatus FNSProfileAddReference(FNSFontProfile iProfile, FNSFontReference iReference);
OSStatus FNSProfileRemoveReference(FNSFontProfile iProfile, FNSFontReference iReference);
OSStatus FNSProfileRemoveIndReference(FNSFontProfile iProfile, UInt32 iIndex);
OSStatus FNSProfileClear(FNSFontProfile iProfile);
OSStatus FNSProfileCountReferences(FNSFontProfile iProfile, ItemCount *oCount);
OSStatus FNSProfileGetIndReference(FNSFontProfile iProfile, UInt32 iWhichReference, FNSFontReference *oReference);
OSStatus FNSProfileMatchReference(FNSFontProfile iProfile, FNSFontReference iReference, FNSMatchOptions iMatchOptions, ItemCount iOutputSize, UInt32 oIndices[], ItemCount *oNumMatches);
OSStatus FNSReferenceCreate(FMFont iFont, FNSObjectVersion iDesiredVersion, FNSFontReference *oReference);
OSStatus FNSReferenceMatchFonts(FNSFontReference iReference, FNSMatchOptions iMatchOptions, ItemCount iOutputSize, FMFont oFonts[], ItemCount *oNumMatches);
OSStatus FNSReferenceCreateFromFamily(FMFontFamily iFamily, FMFontStyle iStyle, FNSObjectVersion iDesiredVersion, FNSFontReference *oReference, FMFontStyle *oActualStyle);
OSStatus FNSReferenceMatchFamilies(FNSFontReference iReference, FNSMatchOptions iMatchOptions, ItemCount iOutputSize, FMFontFamilyInstance oFonts[], ItemCount *oNumMatches);
OSStatus FNSReferenceGetFamilyInfo(FNSFontReference iReference, Str255 oFamilyName, ScriptCode *oFamilyNameScript, FMFontStyle *oActualStyle);
OSStatus FNSReferenceCountNames(FNSFontReference iReference, ItemCount *oNameCount);
OSStatus FNSReferenceGetIndName(FNSFontReference iReference, ItemCount iFontNameIndex, ByteCount iMaximumNameLength, Ptr oName, ByteCount *oActualNameLength, FontNameCode *oFontNameCode, FontPlatformCode *oFontNamePlatform, FontScriptCode *oFontNameScript, FontLanguageCode *oFontNameLanguage);
OSStatus FNSReferenceFindName(FNSFontReference iReference, FontNameCode iFontNameCode, FontPlatformCode iFontNamePlatform, FontScriptCode iFontNameScript, FontLanguageCode iFontNameLanguage, ByteCount iMaximumNameLength, Ptr oName, ByteCount *oActualNameLength, ItemCount *oFontNameIndex);
Boolean FNSEnabled(void);

#ifdef __cplusplus
}
#endif
#endif
#endif
