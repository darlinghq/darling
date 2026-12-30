/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef __LP64__
#include "ATSInternal.h"
#include <CarbonCore/MixedModeCallable.h>
#include <CarbonCore/Folders.h>
#include <CoreServices/FileManager.h>
#include <QD/QD.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

struct ATSFontIterator_ {
	ItemCount index, count;
	ATSUFontID *fonts;
	ATSGeneration generation;
	Boolean restricted;
};

struct ATSFontFamilyIterator_ {
	ATSFontFamilyRef *families;
	ItemCount count, index;
	ATSGeneration generation;
	Boolean restricted;
};

static OSStatus checkScope(ATSFontContext context, const ATSFontFilter *filter, ATSOptionFlags options)
{
	ATSOptionFlags valid = kATSOptionFlagsIterationScopeMask | kATSOptionFlagsIterateByPrecedenceMask;
	ATSOptionFlags scope = options & kATSOptionFlagsIterationScopeMask;
	if (context != kATSFontContextUnspecified && context != kATSFontContextGlobal && context != kATSFontContextLocal)
		return paramErr;
	if ((options & ~valid) || scope > kATSOptionFlagsRestrictedScope)
		return paramErr;
	if (!filter)
		return noErr;
	if (filter->version != kATSFontFilterCurrentVersion)
		return paramErr;
	switch (filter->filterSelector) {
	case kATSFontFilterSelectorUnspecified: case kATSFontFilterSelectorGeneration: case kATSFontFilterSelectorFontFamily:
		return noErr;
	case kATSFontFilterSelectorFontFamilyApplierFunction:
		return filter->filter.fontFamilyApplierFunctionFilter ? noErr : paramErr;
	case kATSFontFilterSelectorFontApplierFunction:
		return filter->filter.fontApplierFunctionFilter ? noErr : paramErr;
	}
	return paramErr;
}

static Boolean matchWithFilter(ATSFontRef font, ATSFontFamilyRef family, const ATSFontFilter *filter, void *data)
{
	if (!filter)
		return true;
	switch (filter->filterSelector) {
	case kATSFontFilterSelectorUnspecified:
		return true;
	case kATSFontFilterSelectorGeneration:
		return ATSFontGetGeneration(font) >= filter->filter.generationFilter;
	case kATSFontFilterSelectorFontFamily:
		return family == filter->filter.fontFamilyFilter;
	case kATSFontFilterSelectorFontFamilyApplierFunction:
		return !_MixedModeCallableProc(filter->filter.fontFamilyApplierFunctionFilter)(family, data);
	case kATSFontFilterSelectorFontApplierFunction:
		return !_MixedModeCallableProc(filter->filter.fontApplierFunctionFilter)(font, data);
	}
	return false;
}

static ATSFontFamilyRef familyForFont(ATSFontRef font)
{
	FMFontFamily family;
	return FMGetFontFamilyInstanceFromFont(font, &family, NULL) == noErr ?
		(ATSFontFamilyRef) (SInt32) family : (ATSFontFamilyRef) -1;
}

OSStatus ATSFontIteratorReset(ATSFontContext iContext, const ATSFontFilter *iFilter, void *iRefCon,
		ATSOptionFlags iOptions, ATSFontIterator *ioIterator)
{
	if (!ioIterator || !*ioIterator)
		return paramErr;
	OSStatus status = checkScope(iContext, iFilter, iOptions);
	if (status != noErr)
		return status;
	ItemCount count;
	status = ATSUFontCount(&count);
	if (status != noErr)
		return status;
	ATSUFontID *fonts = NULL;
	if (count) {
		fonts = calloc(count, sizeof(*fonts));
		if (!fonts)
			return memFullErr;
		ItemCount actual;
		status = ATSUGetFontIDs(fonts, count, &actual);
		if (status != noErr) {
			free(fonts);
			return status;
		}
		if (actual < count)
			count = actual;
	}
	ItemCount matches = 0;
	for (ItemCount i = 0; i < count; i++) {
		ATSFontRef font = (ATSFontRef) fonts[i];
		if (!ATSFontInContext(font, iContext))
			continue;
		if (iFilter && !matchWithFilter(font, familyForFont(font), iFilter, iRefCon))
			continue;
		fonts[matches++] = font;
	}
	ATSFontIterator iterator = *ioIterator;
	free(iterator->fonts);
	iterator->fonts = fonts;
	iterator->count = matches;
	iterator->index = 0;
	iterator->generation = ATSGetGeneration();
	iterator->restricted = (iOptions & kATSOptionFlagsIterationScopeMask) == kATSOptionFlagsRestrictedScope;
	return noErr;
}

OSStatus ATSFontIteratorCreate(ATSFontContext iContext, const ATSFontFilter *iFilter, void *iRefCon,
		ATSOptionFlags iOptions, ATSFontIterator *ioIterator)
{
	if (!ioIterator)
		return paramErr;
	ATSFontIterator iterator = calloc(1, sizeof(*iterator));
	if (!iterator)
		return memFullErr;
	OSStatus status = ATSFontIteratorReset(iContext, iFilter, iRefCon, iOptions, &iterator);
	if (status != noErr) {
		free(iterator);
		return status;
	}
	*ioIterator = iterator;
	return noErr;
}

OSStatus ATSFontIteratorRelease(ATSFontIterator *ioIterator)
{
	if (!ioIterator || !*ioIterator)
		return paramErr;
	free((*ioIterator)->fonts);
	free(*ioIterator);
	*ioIterator = NULL;
	return noErr;
}

OSStatus ATSFontIteratorNext(ATSFontIterator iIterator, ATSFontRef *oFont)
{
	if (!iIterator || !oFont)
		return paramErr;
	if (iIterator->restricted && iIterator->generation != ATSGetGeneration())
		return kATSIterationScopeModified;
	if (iIterator->index >= iIterator->count)
		return kATSIterationCompleted;
	*oFont = iIterator->fonts[iIterator->index++];
	return noErr;
}

OSStatus ATSFontApplyFunction(ATSFontApplierFunction iFunction, void *iRefCon)
{
	if (!iFunction)
		return paramErr;
	ATSFontIterator iterator;
	OSStatus status = ATSFontIteratorCreate(kATSFontContextUnspecified, NULL, NULL, kATSOptionFlagsDefault, &iterator);
	if (status != noErr)
		return status;
	ATSFontRef font;
	while ((status = ATSFontIteratorNext(iterator, &font)) == noErr)
		if ((status = _MixedModeCallableProc(iFunction)(font, iRefCon)) != noErr)
			break;
	ATSFontIteratorRelease(&iterator);
	return status == kATSIterationCompleted ? noErr : status;
}

OSStatus ATSFontFamilyIteratorReset(ATSFontContext iContext, const ATSFontFilter *iFilter, void *iRefCon,
		ATSOptionFlags iOptions, ATSFontFamilyIterator *ioIterator)
{
	if (!ioIterator || !*ioIterator)
		return paramErr;
	ATSFontIterator slots;
	OSStatus status = ATSFontIteratorCreate(iContext, NULL, NULL, iOptions, &slots);
	if (status != noErr)
		return status;
	status = checkScope(iContext, iFilter, iOptions);
	if (status != noErr) {
		ATSFontIteratorRelease(&slots);
		return status;
	}

	ATSFontFamilyRef *families = slots->count ? calloc(slots->count, sizeof(*families)) : NULL;
	if (slots->count && !families) {
		ATSFontIteratorRelease(&slots);
		return memFullErr;
	}
	ItemCount count = 0;
	ATSFontRef font;
	while ((status = ATSFontIteratorNext(slots, &font)) == noErr) {
		ATSFontFamilyRef family = familyForFont(font);
		if (family == (ATSFontFamilyRef) -1)
			continue;
		ItemCount i = 0;
		while (i < count && families[i] != family)
			i++;
		if (i == count && matchWithFilter(font, family, iFilter, iRefCon))
			families[count++] = family;
	}
	ATSFontIteratorRelease(&slots);
	if (status != kATSIterationCompleted) {
		free(families);
		return status;
	}

	ATSFontFamilyIterator iterator = *ioIterator;
	free(iterator->families);
	iterator->families = families;
	iterator->count = count;
	iterator->index = 0;
	iterator->generation = ATSGetGeneration();
	iterator->restricted = (iOptions & kATSOptionFlagsIterationScopeMask) == kATSOptionFlagsRestrictedScope;
	return noErr;
}

OSStatus ATSFontFamilyIteratorCreate(ATSFontContext iContext, const ATSFontFilter *iFilter, void *iRefCon,
		ATSOptionFlags iOptions, ATSFontFamilyIterator *ioIterator)
{
	if (!ioIterator)
		return paramErr;
	ATSFontFamilyIterator iterator = calloc(1, sizeof(*iterator));
	if (!iterator)
		return memFullErr;
	OSStatus status = ATSFontFamilyIteratorReset(iContext, iFilter, iRefCon, iOptions, &iterator);
	if (status != noErr) {
		free(iterator);
		return status;
	}
	*ioIterator = iterator;
	return noErr;
}

OSStatus ATSFontFamilyIteratorRelease(ATSFontFamilyIterator *ioIterator)
{
	if (!ioIterator || !*ioIterator)
		return paramErr;
	free((*ioIterator)->families);
	free(*ioIterator);
	*ioIterator = NULL;
	return noErr;
}

OSStatus ATSFontFamilyIteratorNext(ATSFontFamilyIterator iIterator, ATSFontFamilyRef *oFamily)
{
	if (!iIterator || !oFamily)
		return paramErr;
	if (iIterator->restricted && iIterator->generation != ATSGetGeneration())
		return kATSIterationScopeModified;
	if (iIterator->index >= iIterator->count)
		return kATSIterationCompleted;
	*oFamily = iIterator->families[iIterator->index++];
	return noErr;
}

OSStatus ATSFontFamilyApplyFunction(ATSFontFamilyApplierFunction iFunction, void *iRefCon)
{
	if (!iFunction)
		return paramErr;
	ATSFontFamilyIterator iterator;
	OSStatus status = ATSFontFamilyIteratorCreate(kATSFontContextUnspecified, NULL, NULL, kATSOptionFlagsDefault, &iterator);
	if (status != noErr)
		return status;
	ATSFontFamilyRef family;
	while ((status = ATSFontFamilyIteratorNext(iterator, &family)) == noErr)
		if ((status = _MixedModeCallableProc(iFunction)(family, iRefCon)) != noErr)
			break;
	ATSFontFamilyIteratorRelease(&iterator);
	return status == kATSIterationCompleted ? noErr : status;
}

static Boolean familyFits(ATSFontFamilyRef family)
{
	return (ATSFontFamilyRef) (SInt32) (FMFontFamily) family == family;
}

ATSGeneration ATSFontFamilyGetGeneration(ATSFontFamilyRef iFamily)
{
	Str255 name;
	return ATSFontFamilyGetQuickDrawName(iFamily, name) == noErr ? ATSGetGeneration() : 0;
}

TextEncoding ATSFontFamilyGetEncoding(ATSFontFamilyRef iFamily)
{
	UInt32 encoding;
	if (!familyFits(iFamily) || FMGetFontFamilyTextEncoding((FMFontFamily) iFamily, &encoding) != noErr)
		return kTextEncodingUnknown;
	return encoding;
}

ATSGeneration ATSFontGetGeneration(ATSFontRef iFont)
{
	return ATSFontIDIsActive(iFont) ? ATSGetGeneration() : 0;
}

ATSFontFamilyRef ATSFontFamilyFindFromQuickDrawName(ConstStr255Param iName)
{
	return iName ? (ATSFontFamilyRef) (SInt32) FMGetFontFamilyFromName(iName) : (ATSFontFamilyRef) -1;
}

OSStatus ATSFontFamilyGetQuickDrawName(ATSFontFamilyRef iFamily, Str255 oName)
{
	if (!oName)
		return paramErr;
	if (!familyFits(iFamily))
		return kATSInvalidFontFamilyAccess;
	return FMGetFontFamilyName((FMFontFamily) iFamily, oName);
}

OSStatus ATSFontGetFileSpecification(ATSFontRef iFont, FSSpec *oFile)
{
	if (!oFile)
		return paramErr;
	CTFontDescriptorRef descriptor = ATSFontCopyDescriptorFromID(iFont);
	if (!descriptor)
		return kATSInvalidFontAccess;
	CFURLRef url = CTFontDescriptorCopyAttribute(descriptor, kCTFontURLAttribute);
	CFRelease(descriptor);
	if (!url)
		return kATSInvalidFontContainerAccess;
	UInt8 path[PATH_MAX];
	Boolean gotPath = CFURLGetFileSystemRepresentation(url, true, path, sizeof(path));
	CFRelease(url);
	if (!gotPath)
		return kATSInvalidFontContainerAccess;
	FSRef ref;
	OSStatus status = FSPathMakeRef(path, &ref, NULL);
	return status == noErr ? FSGetCatalogInfo(&ref, kFSCatInfoNone, NULL, NULL, oFile, NULL) : status;
}

#define FM_FONT_ITERATOR_MAGIC 0x464D4669
struct FontIteratorState {
	UInt32 magic;
	ATSFontIterator fonts;
};

_Static_assert(sizeof(struct FontIteratorState) <= sizeof(FMFontIterator), "FMFontIterator storage");

static struct FontIteratorState fontIteratorState(const FMFontIterator* iterator)
{
	struct FontIteratorState state;
	memcpy(&state, iterator, sizeof(state));
	return state;
}

struct FMFilterContext {
	const FMFilter *filter;
	void *refCon;
	char directory[PATH_MAX];
};

static OSStatus matchFMFont(ATSFontRef font, void *data)
{
	const struct FMFilterContext *context = data;
	const FMFilter *filter = context->filter;
	switch (filter->selector) {
	case kFMFontTechnologyFilterSelector: {
		FourCharCode technology;
		return FMGetFontFormat(font, &technology) == noErr &&
			technology == filter->filter.fontTechnologyFilter ? noErr : kFMIterationCompleted;
	}
	case kFMFontContainerFilterSelector: {
		FSSpec spec;
		const FSSpec *wanted = &filter->filter.fontContainerFilter;
		return FMGetFontContainer(font, &spec) == noErr && spec.vRefNum == wanted->vRefNum &&
			spec.parID == wanted->parID && spec.name[0] == wanted->name[0] &&
			!memcmp(spec.name + 1, wanted->name + 1, spec.name[0]) ? noErr : kFMIterationCompleted;
	}
	case kFMGenerationFilterSelector:
		return ATSFontGetGeneration(font) >= filter->filter.generationFilter ? noErr : kFMIterationCompleted;
	case kFMFontFamilyCallbackFilterSelector:
		return InvokeFMFontFamilyCallbackFilterUPP((FMFontFamily) familyForFont(font),
			context->refCon, filter->filter.fontFamilyCallbackFilter);
	case kFMFontCallbackFilterSelector:
		return InvokeFMFontCallbackFilterUPP(font, context->refCon, filter->filter.fontCallbackFilter);
	case kFMFontDirectoryFilterSelector: {
		FSSpec spec;
		FSRef ref;
		UInt8 path[PATH_MAX];
		size_t length = strlen(context->directory);
		return FMGetFontContainer(font, &spec) == noErr && FSpMakeFSRef(&spec, &ref) == noErr &&
			FSRefMakePath(&ref, path, sizeof(path)) == noErr && !strncmp((const char *) path, context->directory, length) &&
			path[length] == '/' ? noErr : kFMIterationCompleted;
	}
	default:
		return kFMIterationCompleted;
	}
}

static OSStatus configureFMIterator(const FMFilter *filter, void *refCon, OptionBits options,
		ATSFontIterator *iterator, Boolean reset)
{
	if (options & ~kFMUseGlobalScopeOption)
		return paramErr;
	struct FMFilterContext context = { .filter = filter, .refCon = refCon };
	ATSFontFilter matcher = {
		.version = kATSFontFilterCurrentVersion,
		.filterSelector = kATSFontFilterSelectorFontApplierFunction,
		.filter.fontApplierFunctionFilter = matchFMFont
	};
	if (filter) {
		if (filter->format != kFMCurrentFilterFormat || filter->selector < kFMFontTechnologyFilterSelector ||
			filter->selector > kFMFontDirectoryFilterSelector ||
			(filter->selector == kFMFontFamilyCallbackFilterSelector && !filter->filter.fontFamilyCallbackFilter) ||
			(filter->selector == kFMFontCallbackFilterSelector && !filter->filter.fontCallbackFilter))
			return paramErr;
		if (filter->selector == kFMFontDirectoryFilterSelector) {
			FSRef directory;
			OSStatus status = FSFindFolder(filter->filter.fontDirectoryFilter.fontFolderDomain, kFontsFolderType, false, &directory);
			if (status != noErr)
				return status;
			status = FSRefMakePath(&directory, (UInt8 *) context.directory, sizeof(context.directory));
			if (status != noErr)
				return status;
		}
	}
	ATSFontContext scope = options & kFMUseGlobalScopeOption ? kATSFontContextGlobal : kATSFontContextUnspecified;
	if (reset)
		return ATSFontIteratorReset(scope, filter ? &matcher : NULL, &context, 0, iterator);
	return ATSFontIteratorCreate(scope, filter ? &matcher : NULL, &context, 0, iterator);
}

OSStatus FMCreateFontIterator(const FMFilter* iFilter, void* iRefCon, OptionBits iOptions, FMFontIterator* ioIterator)
{
	if (!ioIterator)
		return paramErr;
	struct FontIteratorState state = { FM_FONT_ITERATOR_MAGIC, NULL };
	OSStatus status = configureFMIterator(iFilter, iRefCon, iOptions, &state.fonts, false);
	if (status == noErr) {
		memset(ioIterator, 0, sizeof(*ioIterator));
		memcpy(ioIterator, &state, sizeof(state));
	}
	return status;
}

OSStatus FMDisposeFontIterator(FMFontIterator* ioIterator)
{
	if (!ioIterator)
		return paramErr;
	struct FontIteratorState state = fontIteratorState(ioIterator);
	if (state.magic != FM_FONT_ITERATOR_MAGIC)
		return paramErr;
	OSStatus status = ATSFontIteratorRelease(&state.fonts);
	memset(ioIterator, 0, sizeof(*ioIterator));
	return status;
}

OSStatus FMResetFontIterator(const FMFilter* iFilter, void* iRefCon, OptionBits iOptions, FMFontIterator* ioIterator)
{
	if (!ioIterator)
		return paramErr;
	struct FontIteratorState state = fontIteratorState(ioIterator);
	if (state.magic != FM_FONT_ITERATOR_MAGIC)
		return paramErr;
	return configureFMIterator(iFilter, iRefCon, iOptions, &state.fonts, true);
}

OSStatus FMGetNextFont(FMFontIterator* ioIterator, FMFont* oFont)
{
	if (!ioIterator || !oFont)
		return paramErr;
	struct FontIteratorState state = fontIteratorState(ioIterator);
	if (state.magic != FM_FONT_ITERATOR_MAGIC)
		return paramErr;
	ATSFontRef font;
	OSStatus status = ATSFontIteratorNext(state.fonts, &font);
	if (status == noErr)
		*oFont = font;
	return status;
}

static OSStatus validateFamily(FMFontFamily family)
{
	Str255 name;
	return FMGetFontFamilyName(family, name);
}

OSStatus FMCreateFontFamilyInstanceIterator(FMFontFamily iFontFamily, FMFontFamilyInstanceIterator *ioIterator)
{
	if (!ioIterator)
		return paramErr;
	OSStatus status = validateFamily(iFontFamily);
	if (status != noErr)
		return status;
	struct FontIteratorState state = { FM_FONT_ITERATOR_MAGIC, NULL };
	ATSFontFilter filter = { .filterSelector = kATSFontFilterSelectorFontFamily,
		.filter.fontFamilyFilter = (ATSFontFamilyRef) (SInt32) iFontFamily };
	status = ATSFontIteratorCreate(kATSFontContextUnspecified, &filter, NULL, 0, &state.fonts);
	if (status == noErr) {
		memset(ioIterator, 0, sizeof(*ioIterator));
		memcpy(ioIterator, &state, sizeof(state));
	}
	return status;
}

OSStatus FMDisposeFontFamilyInstanceIterator(FMFontFamilyInstanceIterator *ioIterator)
{
	if (!ioIterator)
		return paramErr;
	struct FontIteratorState state;
	memcpy(&state, ioIterator, sizeof(state));
	if (state.magic != FM_FONT_ITERATOR_MAGIC)
		return paramErr;
	OSStatus status = ATSFontIteratorRelease(&state.fonts);
	memset(ioIterator, 0, sizeof(*ioIterator));
	return status;
}

OSStatus FMResetFontFamilyInstanceIterator(FMFontFamily iFontFamily, FMFontFamilyInstanceIterator *ioIterator)
{
	if (!ioIterator)
		return paramErr;
	struct FontIteratorState state;
	memcpy(&state, ioIterator, sizeof(state));
	if (state.magic != FM_FONT_ITERATOR_MAGIC)
		return paramErr;
	OSStatus status = validateFamily(iFontFamily);
	if (status != noErr)
		return status;
	ATSFontFilter filter = { .filterSelector = kATSFontFilterSelectorFontFamily,
		.filter.fontFamilyFilter = (ATSFontFamilyRef) (SInt32) iFontFamily };
	return ATSFontIteratorReset(kATSFontContextUnspecified, &filter, NULL, 0, &state.fonts);
}

OSStatus FMGetNextFontFamilyInstance(FMFontFamilyInstanceIterator *ioIterator, FMFont *oFont,
		FMFontStyle *oStyle, FMFontSize *oSize)
{
	if (!ioIterator || !oFont)
		return paramErr;
	struct FontIteratorState state;
	memcpy(&state, ioIterator, sizeof(state));
	if (state.magic != FM_FONT_ITERATOR_MAGIC)
		return paramErr;
	ATSFontRef font;
	OSStatus status = ATSFontIteratorNext(state.fonts, &font);
	if (status != noErr)
		return status;
	if (oStyle) {
		status = FMGetFontFamilyInstanceFromFont(font, NULL, oStyle);
		if (status != noErr)
			return status;
	}
	*oFont = font;
	if (oSize)
		*oSize = 0; // Scalable faces have no strike size.
	return noErr;
}

OSStatus FMFontGetCGFontRefFromFontFamilyInstance(FMFontFamily iFontFamily, FMFontStyle iStyle,
		CGFontRef* oFont, FMFontStyle* oStyle)
{
	if (!oFont)
		return paramErr;
	FMFont id;
	OSStatus status = FMGetFontFromFontFamilyInstance(iFontFamily, iStyle, &id, oStyle);
	if (status != noErr)
		return status;
	CTFontDescriptorRef descriptor = ATSFontCopyDescriptorFromID(id);
	CTFontRef font = descriptor ? CTFontCreateWithFontDescriptor(descriptor, 1, NULL) : NULL;
	if (descriptor) CFRelease(descriptor);
	if (!font)
		return kFMInvalidFontErr;
	*oFont = CTFontCopyGraphicsFont(font, NULL);
	CFRelease(font);
	return *oFont ? noErr : kFMInvalidFontErr;
}

OSStatus FMGetFontFamilyGeneration(FMFontFamily iFontFamily, FMGeneration* oGeneration)
{
	if (!oGeneration)
		return paramErr;
	ATSGeneration generation = ATSFontFamilyGetGeneration((ATSFontFamilyRef) (SInt32) iFontFamily);
	if (!generation)
		return kFMInvalidFontFamilyErr;
	*oGeneration = generation;
	return noErr;
}

OSStatus FMGetFontGeneration(FMFont iFont, FMGeneration* oGeneration)
{
	if (!oGeneration)
		return paramErr;
	ATSGeneration generation = ATSFontGetGeneration(iFont);
	if (!generation)
		return kFMInvalidFontErr;
	*oGeneration = generation;
	return noErr;
}

OSStatus FMGetFontTable(FMFont iFont, FourCharCode iTag, ByteOffset iOffset, ByteCount iLength,
		void* iBuffer, ByteCount* oActualLength)
{
	return ATSFontGetTable(iFont, iTag, iOffset, iLength, iBuffer, oActualLength);
}

OSStatus FMGetFontContainer(FMFont iFont, FSSpec* oFontContainer)
{
	return ATSFontGetFileSpecification(iFont, oFontContainer);
}

ATSFontFamilyRef FMGetATSFontFamilyRefFromFontFamily(FMFontFamily iFamily)
{
	Str255 name;
	return FMGetFontFamilyName(iFamily, name) == noErr ? (ATSFontFamilyRef) (SInt32) iFamily : (ATSFontFamilyRef) -1;
}

FMFontFamily FMGetFontFamilyFromATSFontFamilyRef(ATSFontFamilyRef iFamily)
{
	Str255 name;
	return ATSFontFamilyGetQuickDrawName(iFamily, name) == noErr ? (FMFontFamily) iFamily : (FMFontFamily) -1;
}

OSStatus FMGetFontContainerFromFontFamilyInstance(FMFontFamily iFontFamily, FMFontStyle iStyle,
		FMFontSize iFontSize, FSSpec* oFontContainer)
{
	if (!oFontContainer)
		return paramErr;
	if (iFontSize) {
		extern OSStatus _QDBitmapFontGetContainer(short family, short size, Style face, FSSpec *spec);
		if (iFontSize < 0)
			return paramErr;
		return _QDBitmapFontGetContainer(iFontFamily, iFontSize, iStyle, oFontContainer);
	}
	FMFont font;
	OSStatus status = FMGetFontFromFontFamilyInstance(iFontFamily, iStyle, &font, NULL);
	return status == noErr ? FMGetFontContainer(font, oFontContainer) : status;
}
#endif
