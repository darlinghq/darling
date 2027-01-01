// Copyright (C) 2026 Lubos Dolezel

#include <HIToolbox/Translation.h>
#include <CarbonCore/MacMemory.h>
#include <CarbonCore/MixedModeCallable.h>
#include <string.h>

#if !__LP64__
OSErr ExtendFileTypeList(const FileType* originalTypeList, short numberOriginalTypes, FileType* extendedTypeList, short* numberExtendedTypes)
{
	if (!numberExtendedTypes || numberOriginalTypes < 0 || *numberExtendedTypes < 0 ||
		(numberOriginalTypes && !originalTypeList) || (*numberExtendedTypes && !extendedTypeList))
		return paramErr;
	if (*numberExtendedTypes < numberOriginalTypes)
		return buf2SmallErr;
	// Without translation components the native formats are the full list.
	if (numberOriginalTypes)
		memmove(extendedTypeList, originalTypeList, numberOriginalTypes * sizeof(*originalTypeList));
	*numberExtendedTypes = numberOriginalTypes;
	return noErr;
}

OSErr GetDocumentKindString(short docVRefNum, OSType docType, OSType docCreator, Str63 kindString)
{
	if (!kindString)
		return paramErr;
	kindString[0] = 0;

	CFStringRef description = NULL;
	OSStatus status = LSCopyKindStringForTypeInfo(docType, docCreator, NULL, &description);

	if (status != noErr)
		return (OSErr) status;

	CFIndex length = 0;

	CFStringGetBytes(description, CFRangeMake(0, CFStringGetLength(description)), CFStringGetSystemEncoding(),
		'?', false, kindString + 1, 63, &length);
	CFRelease(description);
	kindString[0] = (UInt8) length;
	return noErr;
}

GetScrapDataUPP NewGetScrapDataUPP(GetScrapDataProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeGetScrapDataUPP(GetScrapDataUPP userUPP)
{
}

OSErr InvokeGetScrapDataUPP(ScrapType requestedFormat, Handle dataH, void* srcDataGetterRefCon, GetScrapDataUPP userUPP)
{
	return userUPP ? _MixedModeCallableProc(userUPP)(requestedFormat, dataH, srcDataGetterRefCon) : paramErr;
}

OSErr TranslateScrap(GetScrapDataUPP sourceDataGetter, void* sourceDataGetterRefCon, ScrapType destinationFormat, Handle destinationData, short progressDialogID)
{
	if (!sourceDataGetter || !destinationData)
		return paramErr;
	Handle data = NewHandle(0);

	if (!data)
		return memFullErr;

	// There are no translation components. The getter may supply the format directly.
	OSErr status = InvokeGetScrapDataUPP(destinationFormat, data, sourceDataGetterRefCon, sourceDataGetter);

	if (status == noErr)
		status = PtrToXHand(*data, destinationData, GetHandleSize(data));
	DisposeHandle(data);
	return status;
}
static OSStatus copyApplicationURL(OSType signature, CFURLRef* url)
{
	if (!signature)
		return paramErr;
	return LSFindApplicationForInfo(signature, NULL, NULL, NULL, url);
}

static OSStatus copySpecURL(const FSSpec* spec, CFURLRef* url)
{
	FSRef ref;
	OSStatus status = FSpMakeFSRef(spec, &ref);

	if (status != noErr)
		return status;
	*url = CFURLCreateFromFSRef(kCFAllocatorDefault, &ref);
	return *url ? noErr : memFullErr;
}

static OSErr copyNativeTypes(CFURLRef application, FileType* nativeTypes)
{
	CFBundleRef bundle = CFBundleCreate(kCFAllocatorDefault, application);
	size_t count = 0;

	// GUESS: use a zero terminator within the fixed-size TypesBlock.
	memset(nativeTypes, 0, sizeof(TypesBlock));
	if (!bundle)
		return noPrefAppErr;
	CFTypeRef documents = CFBundleGetValueForInfoDictionaryKey(bundle, CFSTR("CFBundleDocumentTypes"));
	if (documents && CFGetTypeID(documents) == CFArrayGetTypeID())
	{
		for (CFIndex i = 0; i < CFArrayGetCount(documents); i++)
		{
			CFTypeRef document = CFArrayGetValueAtIndex(documents, i);
			if (CFGetTypeID(document) != CFDictionaryGetTypeID())
				continue;
			CFTypeRef role = CFDictionaryGetValue(document, CFSTR("CFBundleTypeRole"));
			if (role && CFEqual(role, CFSTR("None")))
				continue;
			CFTypeRef types = CFDictionaryGetValue(document, CFSTR("CFBundleTypeOSTypes"));
			if (!types || CFGetTypeID(types) != CFArrayGetTypeID())
				continue;
			for (CFIndex j = 0; j < CFArrayGetCount(types); j++)
			{
				CFTypeRef type = CFArrayGetValueAtIndex(types, j);
				UInt8 bytes[4];
				CFIndex length = 0;
				if (CFGetTypeID(type) != CFStringGetTypeID() || CFStringGetLength(type) != 4 ||
				    CFStringGetBytes(type, CFRangeMake(0, 4), kCFStringEncodingMacRoman, 0, false,
					    bytes, sizeof(bytes), &length) != 4 || length != 4)
					continue;
				FileType code = ((UInt32) bytes[0] << 24) | ((UInt32) bytes[1] << 16) |
					((UInt32) bytes[2] << 8) | bytes[3];
				size_t at = 0;
				while (at < count && nativeTypes[at] != code)
					at++;
				if (at == count && count < sizeof(TypesBlock) / sizeof(FileType) - 1)
					nativeTypes[count++] = code;
			}
		}
	}
	CFRelease(bundle);
	return noErr;
}

OSErr GetFileTypesThatAppCanNativelyOpen(short appVRefNumHint, OSType appSignature, FileType* nativeTypes)
{
	if (!nativeTypes)
		return paramErr;
	memset(nativeTypes, 0, sizeof(TypesBlock));
	CFURLRef application = NULL;
	OSStatus status = copyApplicationURL(appSignature, &application);

	if (status != noErr)
		return (OSErr) status;
	status = copyNativeTypes(application, nativeTypes);
	CFRelease(application);
	return (OSErr) status;
}

static OSErr classifyDocument(const FSSpec* document, CFURLRef application, const FileType* types,
	DocOpenMethod* method)
{
	FInfo info;
	OSErr status = FSpGetFInfo(document, &info);
	if (status != noErr)
		return status;
	if (types)
	{
		for (size_t i = 0; i < sizeof(TypesBlock) / sizeof(FileType) && types[i]; i++)
		{
			if (types[i] == info.fdType)
			{
				*method = domNative;
				return noErr;
			}
			if (types[i] == '****')
				*method = domWildcard;
		}
		return noErr;
	}
	if (!application)
		return noErr;
	CFURLRef url;
	status = (OSErr) copySpecURL(document, &url);
	if (status != noErr)
		return status;
	Boolean accepted = false;
	status = (OSErr) LSCanURLAcceptURL(url, application, kLSRolesAll, kLSAcceptDefault, &accepted);
	CFRelease(url);
	if (status == noErr && accepted)
		*method = domNative;
	return status;
}

OSErr CanDocBeOpened(const FSSpec* targetDocument, short appVRefNumHint, OSType appSignature,
	const FileType* nativeTypes, Boolean onlyNative, DocOpenMethod* howToOpen, FileTranslationSpec* howToTranslate)
{
	if (!targetDocument || !howToOpen)
		return paramErr;
	*howToOpen = domCannot;
	CFURLRef application = NULL;
	if (!nativeTypes)
	{
		OSStatus status = copyApplicationURL(appSignature, &application);
		if (status != noErr)
			return (OSErr) status;
	}
	// There are no translation extensions, so only native types can be opened.
	OSErr status = classifyDocument(targetDocument, application, nativeTypes, howToOpen);
	if (application)
		CFRelease(application);
	return status;
}

short GetFileTranslationPaths(const FSSpec* srcDocument, FileType dstDocType, unsigned short maxResultCount,
	FileTranslationSpecArrayPtr resultBuffer)
{
	if (!srcDocument || (maxResultCount && !resultBuffer))
		return 0;
	// There are no translation extensions to enumerate.
	return 0;
}

OSErr GetPathFromTranslationDialog(const FSSpec* theDocument, const FSSpec* theApplication, TypesBlockPtr typeList,
	DocOpenMethod* howToOpen, FileTranslationSpec* howToTranslate)
{
	if (!theDocument || !howToOpen || (!theApplication && !typeList))
		return paramErr;
	*howToOpen = domCannot;
	CFURLRef application = NULL;
	if (!typeList)
	{
		OSStatus status = copySpecURL(theApplication, &application);
		if (status != noErr)
			return (OSErr) status;
	}
	OSErr status = classifyDocument(theDocument, application, typeList, howToOpen);
	if (application)
		CFRelease(application);
	if (status != noErr)
		return status;
	return *howToOpen == domCannot ? noTranslationPathErr : noErr;
}

OSErr TranslateFile(const FSSpec* sourceDocument, const FSSpec* destinationDocument, const FileTranslationSpec* howToTranslate)
{
	// There is no extension to execute a translation. Mac OS X 10.14.4 returns paramErr for a specification it cannot
	// use (measured).
	return paramErr;
}

OSErr GetTranslationExtensionName(const FileTranslationSpec* translationMethod, Str31 extensionName)
{
	// No translation method names an extension. Measured on Mac OS X 10.14.4: paramErr
	if (extensionName)
		extensionName[0] = 0;
	return paramErr;
}

OSErr SetTranslationAdvertisement(TranslationRefNum refNum, PicHandle advertisement)
{
	// No translation sessions exist without an extension; the call succeeds (measured on Mac OS X 10.14.4)
	return noErr;
}

OSErr UpdateTranslationProgress(TranslationRefNum refNum, short percentDone, Boolean* canceled)
{
	// As measured on Mac OS X 10.14.4: no error, and nothing was canceled
	if (!canceled)
		return paramErr;
	*canceled = false;
	return noErr;
}
#endif
