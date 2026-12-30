// Copyright (C) 2026 Lubos Dolezel

#ifndef _HITOOLBOX_TRANSLATIONEXTENSIONS_H_
#define _HITOOLBOX_TRANSLATIONEXTENSIONS_H_

#include <ApplicationServices/ApplicationServices.h>

#ifdef __cplusplus
extern "C" {
#endif

#if !__LP64__
#pragma pack(push, 2)

enum {
	kSupportsFileTranslation = 1,
	kSupportsScrapTranslation = 2,
	kTranslatorCanGenerateFilename = 4,
	taDstDocNeedsResourceFork = 1,
	taDstIsAppTranslation = 2
};

typedef OSType FileType;
typedef ResType ScrapType;
typedef UInt32 TranslationAttributes;
typedef long TranslationRefNum;

typedef struct FileTypeSpec {
	FileType format;
	long hint;
	TranslationAttributes flags;
	OSType catInfoType;
	OSType catInfoCreator;
} FileTypeSpec;

typedef struct FileTranslationList {
	unsigned long modDate;
	unsigned long groupCount;
} FileTranslationList;
typedef FileTranslationList* FileTranslationListPtr;
typedef FileTranslationListPtr* FileTranslationListHandle;

typedef struct ScrapTypeSpec {
	ScrapType format;
	long hint;
} ScrapTypeSpec;

typedef struct ScrapTranslationList {
	unsigned long modDate;
	unsigned long groupCount;
} ScrapTranslationList;
typedef ScrapTranslationList* ScrapTranslationListPtr;
typedef ScrapTranslationListPtr* ScrapTranslationListHandle;

enum {
	kTranslateGetFileTranslationList = 0,
	kTranslateIdentifyFile = 1,
	kTranslateTranslateFile = 2,
	kTranslateGetTranslatedFilename = 3,
	kTranslateGetScrapTranslationList = 10,
	kTranslateIdentifyScrap = 11,
	kTranslateTranslateScrap = 12,
	kTranslateGetScrapTranslationListConsideringData = 13
};

typedef ComponentResult (*DoGetFileTranslationListProcPtr)(ComponentInstance self, FileTranslationListHandle translationList);
typedef ComponentResult (*DoIdentifyFileProcPtr)(ComponentInstance self, const FSSpec* theDocument, FileType* docType);
typedef ComponentResult (*DoTranslateFileProcPtr)(ComponentInstance self, TranslationRefNum refNum, const FSSpec* sourceDocument, FileType srcType, long srcTypeHint, const FSSpec* dstDoc, FileType dstType, long dstTypeHint);
typedef ComponentResult (*DoGetTranslatedFilenameProcPtr)(ComponentInstance self, FileType dstType, long dstTypeHint, FSSpec* theDocument);
typedef ComponentResult (*DoGetScrapTranslationListProcPtr)(ComponentInstance self, ScrapTranslationListHandle list);
typedef ComponentResult (*DoIdentifyScrapProcPtr)(ComponentInstance self, const void* dataPtr, Size dataLength, ScrapType* dataFormat);
typedef ComponentResult (*DoTranslateScrapProcPtr)(ComponentInstance self, TranslationRefNum refNum, const void* srcDataPtr, Size srcDataLength, ScrapType srcType, long srcTypeHint, Handle dstData, ScrapType dstType, long dstTypeHint);

OSErr SetTranslationAdvertisement(TranslationRefNum refNum, PicHandle advertisement);
OSErr UpdateTranslationProgress(TranslationRefNum refNum, short percentDone, Boolean* canceled);

#pragma pack(pop)
#endif

#ifdef __cplusplus
}
#endif

#endif
