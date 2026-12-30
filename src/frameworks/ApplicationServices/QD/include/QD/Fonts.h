/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef _QD_Fonts_H_
#define _QD_Fonts_H_

#include <QD/QD.h>

#ifndef __LP64__
#include <ATS/ATSFont.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef SInt16 FMFontSize;

typedef struct FMFontIterator {
	UInt32 reserved[16];
} FMFontIterator;

typedef struct FMFontFamilyInstance {
	FMFontFamily fontFamily;
	FMFontStyle fontStyle;
} FMFontFamilyInstance;
typedef struct FMFontFamilyInstanceIterator {
	UInt32 reserved[16];
} FMFontFamilyInstanceIterator;

typedef UInt32 FMFilterSelector;
enum {
	kFMCurrentFilterFormat = 0,
	kFMUseGlobalScopeOption = 1,
	kFMFontTechnologyFilterSelector = 1,
	kFMFontContainerFilterSelector = 2,
	kFMGenerationFilterSelector = 3,
	kFMFontFamilyCallbackFilterSelector = 4,
	kFMFontCallbackFilterSelector = 5,
	kFMFontDirectoryFilterSelector = 6,
	kFMTrueTypeFontTechnology = 'true',
	kFMPostScriptFontTechnology = 'typ1'
};
#pragma pack(push, 2)
typedef struct FMFontDirectoryFilter {
	SInt16 fontFolderDomain;
	UInt32 reserved[2];
} FMFontDirectoryFilter;
struct FMFilter {
	UInt32 format;
	FMFilterSelector selector;
	union {
		FourCharCode fontTechnologyFilter;
		FSSpec fontContainerFilter;
		FMGeneration generationFilter;
		FMFontFamilyCallbackFilterUPP fontFamilyCallbackFilter;
		FMFontCallbackFilterUPP fontCallbackFilter;
		FMFontDirectoryFilter fontDirectoryFilter;
	} filter;
};
#pragma pack(pop)

void SetFScaleDisable(Boolean fscaleDisable);
void SetFractEnable(Boolean fractEnable);
OSStatus FMCreateFontFamilyInstanceIterator(FMFontFamily iFontFamily, FMFontFamilyInstanceIterator *ioIterator);
OSStatus FMDisposeFontFamilyInstanceIterator(FMFontFamilyInstanceIterator *ioIterator);
OSStatus FMResetFontFamilyInstanceIterator(FMFontFamily iFontFamily, FMFontFamilyInstanceIterator *ioIterator);
OSStatus FMGetNextFontFamilyInstance(FMFontFamilyInstanceIterator *ioIterator, FMFont *oFont, FMFontStyle *oStyle, FMFontSize *oSize);
OSStatus FMGetFontFormat(FMFont iFont, FourCharCode *oFormat);
OSStatus FMGetFontTableDirectory(FMFont iFont, ByteCount iLength, void *iBuffer, ByteCount *oActualLength);
OSStatus FMGetFontFamilyResource(FMFontFamily iFontFamily, FMFontStyle iFontStyle, FMFontSize iFontSize,
		ByteCount iBufferSize, void *ioBuffer, ByteCount *oSize);

OSStatus FMFontGetCGFontRefFromFontFamilyInstance(FMFontFamily iFontFamily, FMFontStyle iStyle, CGFontRef *oFont, FMFontStyle *oStyle);
short GetDefFontSize(void);
OSStatus FMCreateFontIterator(const FMFilter *iFilter, void *iRefCon, OptionBits iOptions, FMFontIterator *ioIterator);
OSStatus FMDisposeFontIterator(FMFontIterator *ioIterator);
OSStatus FMResetFontIterator(const FMFilter *iFilter, void *iRefCon, OptionBits iOptions, FMFontIterator *ioIterator);
OSStatus FMGetNextFont(FMFontIterator *ioIterator, FMFont *oFont);
OSStatus FMGetFontFamilyGeneration(FMFontFamily iFontFamily, FMGeneration *oGeneration);
OSStatus FMGetFontTable(FMFont iFont, FourCharCode iTag, ByteOffset iOffset, ByteCount iLength, void *iBuffer, ByteCount *oActualLength);
OSStatus FMGetFontGeneration(FMFont iFont, FMGeneration *oGeneration);
OSStatus FMGetFontContainer(FMFont iFont, FSSpec *oFontContainer);
ATSFontFamilyRef FMGetATSFontFamilyRefFromFontFamily(FMFontFamily iFamily);
FMFontFamily FMGetFontFamilyFromATSFontFamilyRef(ATSFontFamilyRef iFamily);
OSStatus FMGetFontContainerFromFontFamilyInstance(FMFontFamily iFontFamily, FMFontStyle iStyle, FMFontSize iFontSize, FSSpec *oFontContainer);

#ifdef __cplusplus
}
#endif
#endif
#include <QD/FontSync.h>

#endif
