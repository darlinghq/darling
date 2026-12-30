/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef _ATS_ATSFont_H_
#define _ATS_ATSFont_H_

#include <ATS/ATS.h>

#ifndef __LP64__
#include <CarbonCore/Files.h>
#include <CarbonCore/TextCommon.h>
#endif

#ifdef __cplusplus
extern "C" {
#endif

OSStatus ATSFontGetName(ATSFontRef iFont, ATSOptionFlags iOptions, CFStringRef *oName);
OSStatus ATSFontGetTableDirectory(ATSFontRef iFont, ByteCount iBufferSize, void *ioBuffer, ByteCount *oSize);
OSStatus ATSFontGetVerticalMetrics(ATSFontRef iFont, ATSOptionFlags iOptions, ATSFontMetrics *oMetrics);

#ifndef __LP64__


typedef UInt32 ATSFontContext;
enum {
	kATSFontContextUnspecified = 0,
	kATSFontContextGlobal = 1,
	kATSFontContextLocal = 2
};
typedef UInt32 ATSFontFormat;
typedef UInt32 ATSFontContainerRef;
enum {
	kATSFontFormatUnspecified = 0,
	kATSFontContainerRefUnspecified = 0,
	kATSOptionFlagsIterateByPrecedenceMask = 1 << 5,
	kATSOptionFlagsProcessSubdirectories = 1 << 6,
	kATSOptionFlagsDoNotNotify = 1 << 7,
	kATSOptionFlagsUseDataForkAsResourceFork = 1 << 8,
	kATSOptionFlagsUseResourceFork = 2 << 8,
	kATSOptionFlagsUseDataFork = 3 << 8,
	kATSOptionFlagsIterationScopeMask = 7 << 12,
	kATSOptionFlagsDefaultScope = 0,
	kATSOptionFlagsUnRestrictedScope = 1 << 12,
	kATSOptionFlagsRestrictedScope = 2 << 12
};
typedef struct ATSFontIterator_ *ATSFontIterator;
typedef struct ATSFontFamilyIterator_ *ATSFontFamilyIterator;
typedef OSStatus (*ATSFontApplierFunction)(ATSFontRef iFont, void *iRefCon);
typedef OSStatus (*ATSFontFamilyApplierFunction)(ATSFontFamilyRef iFamily, void *iRefCon);

typedef enum ATSFontFilterSelector {
	kATSFontFilterSelectorUnspecified = 0,
	kATSFontFilterSelectorGeneration = 3,
	kATSFontFilterSelectorFontFamily = 7,
	kATSFontFilterSelectorFontFamilyApplierFunction = 8,
	kATSFontFilterSelectorFontApplierFunction = 9
} ATSFontFilterSelector;
enum { kATSFontFilterCurrentVersion = 0 };

#pragma pack(push, 2)
typedef struct ATSFontFilter {
	UInt32 version;
	ATSFontFilterSelector filterSelector;
	union {
		ATSGeneration generationFilter;
		ATSFontFamilyRef fontFamilyFilter;
		ATSFontFamilyApplierFunction fontFamilyApplierFunctionFilter;
		ATSFontApplierFunction fontApplierFunctionFilter;
	} filter;
} ATSFontFilter;
typedef struct ATSFontQuerySourceContext {
	UInt32 version;
	void *refCon;
	CFAllocatorRetainCallBack retain;
	CFAllocatorReleaseCallBack release;
} ATSFontQuerySourceContext;
#pragma pack(pop)

typedef enum ATSFontNotifyAction {
	kATSFontNotifyActionFontsChanged = 1,
	kATSFontNotifyActionDirectoriesChanged = 2
} ATSFontNotifyAction;
typedef enum ATSFontQueryMessageID {
	kATSQueryActivateFontMessage = 'atsa'
} ATSFontQueryMessageID;
typedef CFPropertyListRef (*ATSFontQueryCallback)(ATSFontQueryMessageID msgid, CFPropertyListRef data, void *refCon);

#define kATSQueryClientPID CFSTR("ATS client pid")
#define kATSQueryQDFamilyName CFSTR("font family name")
#define kATSQueryFontName CFSTR("font name")
#define kATSQueryFontPostScriptName CFSTR("font PS name")
#define kATSQueryFontNameTableEntries CFSTR("font name table entries")
#define kATSFontNameTableCode CFSTR("font name code")
#define kATSFontNameTablePlatform CFSTR("font platform code")
#define kATSFontNameTableScript CFSTR("font script code")
#define kATSFontNameTableLanguage CFSTR("font language code")
#define kATSFontNameTableBytes CFSTR("font name table bytes")

OSStatus ATSFontActivateFromFileSpecification(const FSSpec *iFile, ATSFontContext iContext, ATSFontFormat iFormat,
		void *iReserved, ATSOptionFlags iOptions, ATSFontContainerRef *oContainer);
OSStatus ATSFontActivateFromMemory(LogicalAddress iData, ByteCount iLength, ATSFontContext iContext,
		ATSFontFormat iFormat, void *iReserved, ATSOptionFlags iOptions, ATSFontContainerRef *oContainer);
OSStatus ATSFontDeactivate(ATSFontContainerRef iContainer, void *iRefCon, ATSOptionFlags iOptions);
OSStatus ATSFontFindFromContainer(ATSFontContainerRef iContainer, ATSOptionFlags iOptions,
		ItemCount iCount, ATSFontRef ioArray[], ItemCount *oCount);
OSStatus ATSFontGetFontFamilyResource(ATSFontRef iFont, ByteCount iBufferSize, void *ioBuffer, ByteCount *oSize);
OSStatus ATSFontNotify(ATSFontNotifyAction action, void *info);
CFRunLoopSourceRef ATSCreateFontQueryRunLoopSource(CFIndex queryOrder, CFIndex sourceOrder,
		ATSFontQueryCallback callout, const ATSFontQuerySourceContext *context);

OSStatus ATSFontFamilyApplyFunction(ATSFontFamilyApplierFunction iFunction, void *iRefCon);
OSStatus ATSFontFamilyIteratorCreate(ATSFontContext iContext, const ATSFontFilter *iFilter, void *iRefCon, ATSOptionFlags iOptions, ATSFontFamilyIterator *ioIterator);
OSStatus ATSFontFamilyIteratorRelease(ATSFontFamilyIterator *ioIterator);
OSStatus ATSFontFamilyIteratorReset(ATSFontContext iContext, const ATSFontFilter *iFilter, void *iRefCon, ATSOptionFlags iOptions, ATSFontFamilyIterator *ioIterator);
OSStatus ATSFontFamilyIteratorNext(ATSFontFamilyIterator iIterator, ATSFontFamilyRef *oFamily);
ATSGeneration ATSFontFamilyGetGeneration(ATSFontFamilyRef iFamily);
TextEncoding ATSFontFamilyGetEncoding(ATSFontFamilyRef iFamily);
OSStatus ATSFontApplyFunction(ATSFontApplierFunction iFunction, void *iRefCon);
OSStatus ATSFontIteratorCreate(ATSFontContext iContext, const ATSFontFilter *iFilter, void *iRefCon, ATSOptionFlags iOptions, ATSFontIterator *ioIterator);
OSStatus ATSFontIteratorRelease(ATSFontIterator *ioIterator);
OSStatus ATSFontIteratorReset(ATSFontContext iContext, const ATSFontFilter *iFilter, void *iRefCon, ATSOptionFlags iOptions, ATSFontIterator *ioIterator);
OSStatus ATSFontIteratorNext(ATSFontIterator iIterator, ATSFontRef *oFont);
ATSGeneration ATSFontGetGeneration(ATSFontRef iFont);
ATSFontFamilyRef ATSFontFamilyFindFromQuickDrawName(ConstStr255Param iName);
OSStatus ATSFontFamilyGetQuickDrawName(ATSFontFamilyRef iFamily, Str255 oName);
OSStatus ATSFontGetFileSpecification(ATSFontRef iFont, FSSpec *oFile);

#endif
#ifdef __cplusplus
}
#endif
#endif
