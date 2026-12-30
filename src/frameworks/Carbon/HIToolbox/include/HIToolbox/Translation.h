// Copyright (C) 2026 Lubos Dolezel

#ifndef _HITOOLBOX_TRANSLATION_H_
#define _HITOOLBOX_TRANSLATION_H_

#include <CoreServices/CoreServices.h>
#include <HIToolbox/TranslationExtensions.h>

#ifdef __cplusplus
extern "C" {
#endif

#if !__LP64__
#pragma pack(push, 2)
typedef short DocOpenMethod;
enum {
	domCannot = 0,
	domNative = 1,
	domTranslateFirst = 2,
	domWildcard = 3,
	kTranslationScrapProgressDialogID = -16555
};

typedef OSType TypesBlock[64];
typedef OSType* TypesBlockPtr;

typedef struct FileTranslationSpec {
	OSType componentSignature;
	const void* translationSystemInfo;
	FileTypeSpec src;
	FileTypeSpec dst;
} FileTranslationSpec;
typedef FileTranslationSpec* FileTranslationSpecArrayPtr;
typedef FileTranslationSpecArrayPtr* FileTranslationSpecArrayHandle;
#pragma pack(pop)
typedef OSErr (*GetScrapDataProcPtr)(ScrapType requestedFormat, Handle dataH, void* srcDataGetterRefCon);
typedef GetScrapDataProcPtr GetScrapDataUPP;

OSErr GetFileTypesThatAppCanNativelyOpen(short appVRefNumHint, OSType appSignature, FileType* nativeTypes);
OSErr CanDocBeOpened(const FSSpec* targetDocument, short appVRefNumHint, OSType appSignature, const FileType* nativeTypes, Boolean onlyNative, DocOpenMethod* howToOpen, FileTranslationSpec* howToTranslate);
short GetFileTranslationPaths(const FSSpec* srcDocument, FileType dstDocType, unsigned short maxResultCount, FileTranslationSpecArrayPtr resultBuffer);
OSErr GetPathFromTranslationDialog(const FSSpec* theDocument, const FSSpec* theApplication, TypesBlockPtr typeList, DocOpenMethod* howToOpen, FileTranslationSpec* howToTranslate);
OSErr TranslateFile(const FSSpec* sourceDocument, const FSSpec* destinationDocument, const FileTranslationSpec* howToTranslate);
OSErr GetTranslationExtensionName(const FileTranslationSpec* translationMethod, Str31 extensionName);
OSErr ExtendFileTypeList(const FileType* originalTypeList, short numberOriginalTypes, FileType* extendedTypeList, short* numberExtendedTypes);
OSErr GetDocumentKindString(short docVRefNum, OSType docType, OSType docCreator, Str63 kindString);
GetScrapDataUPP NewGetScrapDataUPP(GetScrapDataProcPtr userRoutine);
void DisposeGetScrapDataUPP(GetScrapDataUPP userUPP);
OSErr InvokeGetScrapDataUPP(ScrapType requestedFormat, Handle dataH, void* srcDataGetterRefCon, GetScrapDataUPP userUPP);
OSErr TranslateScrap(GetScrapDataUPP sourceDataGetter, void* sourceDataGetterRefCon, ScrapType destinationFormat, Handle destinationData, short progressDialogID);
#endif

#ifdef __cplusplus
}
#endif

#endif
