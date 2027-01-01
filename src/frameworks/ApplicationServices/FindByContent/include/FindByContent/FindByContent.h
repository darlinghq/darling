/* Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#ifndef _FINDBYCONTENT_H_
#define _FINDBYCONTENT_H_

#include <CoreServices/CoreServices.h>

#if !__LP64__
#ifdef __cplusplus
extern "C" {
#endif

enum {
	kFBCenglishHighWord = (long) 0x80000000,
	kFBCdefaultLanguagesHighWord = (long) 0xff800000,
	kFBCnotAllFoldersSearchable = -30533,
	kFBCsummarizationFailed = -30533,
	kFBCphIndexing = 0,
	kFBCphFlushing = 1,
	kFBCphMerging = 2,
	kFBCphMakingIndexAccessor = 3,
	kFBCphCompacting = 4,
	kFBCphIndexWaiting = 5,
	kFBCphSearching = 6,
	kFBCphMakingAccessAccessor = 7,
	kFBCphAccessWaiting = 8,
	kFBCphSummarizing = 9,
	kFBCphIdle = 10,
	kFBCphCanceling = 11,
};

typedef struct OpaqueFBCSearchSession* FBCSearchSession;
typedef struct OpaqueFBCSummaryRef* FBCSummaryRef;
typedef char* FBCWordItem;
typedef FBCWordItem* FBCWordList;
typedef Boolean (*FBCCallbackProcPtr)(UInt16 phase, float percentDone, void* data);
typedef Boolean (*FBCHitTestProcPtr)(const FSRef* theFile, void* data);
typedef FBCCallbackProcPtr FBCCallbackUPP;
typedef FBCHitTestProcPtr FBCHitTestUPP;

FBCCallbackUPP NewFBCCallbackUPP(FBCCallbackProcPtr userRoutine);
void DisposeFBCCallbackUPP(FBCCallbackUPP userUPP);
Boolean InvokeFBCCallbackUPP(UInt16 phase, float percentDone, void *data, FBCCallbackUPP userUPP);
void FBCSetSessionCallback(FBCSearchSession searchSession, FBCCallbackUPP fn, void *data);
void FBCSetCallback(FBCCallbackUPP fn, void *data);
FBCHitTestUPP NewFBCHitTestUPP(FBCHitTestProcPtr userRoutine);
void DisposeFBCHitTestUPP(FBCHitTestUPP userUPP);
Boolean InvokeFBCHitTestUPP(const FSRef *theFile, void *data, FBCHitTestUPP userUPP);
void FBCSetSessionHitTest(FBCSearchSession theSession, FBCHitTestUPP fn, void *data);
void FBCSetHeapReservation(UInt32 bytes);
Boolean FBCVolumeIsIndexed(SInt16 theVRefNum);
Boolean FBCVolumeIsRemote(SInt16 theVRefNum);
OSErr FBCVolumeIndexTimeStamp(SInt16 theVRefNum, UInt32 *timeStamp);
OSErr FBCVolumeIndexPhysicalSize(SInt16 theVRefNum, UInt32 *size);
OSErr FBCCreateSearchSession(FBCSearchSession *searchSession);
OSErr FBCCloneSearchSession(FBCSearchSession original, FBCSearchSession *clone);
OSErr FBCAddAllVolumesToSession(FBCSearchSession theSession, Boolean includeRemote);
OSErr FBCSetSessionVolumes(FBCSearchSession theSession, const SInt16 vRefNums[], UInt16 numVolumes);
OSErr FBCAddVolumeToSession(FBCSearchSession theSession, SInt16 vRefNum);
OSErr FBCRemoveVolumeFromSession(FBCSearchSession theSession, SInt16 vRefNum);
OSErr FBCGetSessionVolumeCount(FBCSearchSession theSession, UInt16 *count);
OSErr FBCGetSessionVolumes(FBCSearchSession theSession, SInt16 vRefNums[], UInt16 *numVolumes);
OSErr FBCDoQuerySearch(FBCSearchSession theSession, char *queryText, const FSSpec targetDirs[], UInt32
	numTargets, UInt32 maxHits, UInt32 maxHitWords);
OSErr FBCDoCFStringSearch(FBCSearchSession theSession, CFStringRef queryString, const FSSpec
	targetDirs[], UInt32 numTargets, UInt32 maxHits, UInt32 maxHitWords);
OSErr FBCDoExampleSearch(FBCSearchSession theSession, const UInt32 *exampleHitNums, UInt32 numExamples,
	const FSSpec targetDirs[], UInt32 numTargets, UInt32 maxHits, UInt32 maxHitWords);
OSErr FBCBlindExampleSearch(const FSSpec examples[], UInt32 numExamples, const FSSpec targetDirs[],
	UInt32 numTargets, UInt32 maxHits, UInt32 maxHitWords, Boolean allIndexes, Boolean includeRemote,
	FBCSearchSession *theSession);
OSErr FBCBlindExampleSearchWithCallback(const FSSpec examples[], UInt32 numExamples, const FSSpec
	targetDirs[], UInt32 numTargets, UInt32 maxHits, UInt32 maxHitWords, Boolean allIndexes, Boolean
	includeRemote, FBCSearchSession *theSession, FBCCallbackUPP callback, void *callbackData, FBCHitTestUPP
	userHitTest, void *userHitTestData);
OSErr FBCGetHitCount(FBCSearchSession theSession, UInt32 *count);
OSErr FBCGetHitDocument(FBCSearchSession theSession, UInt32 hitNumber, FSSpec *theDocument);
OSErr FBCGetHitDocumentRef(FBCSearchSession theSession, UInt32 hitNumber, FSRef *theDocument);
OSErr FBCGetHitScore(FBCSearchSession theSession, UInt32 hitNumber, float *score);
OSErr FBCSummarize(const void *inBuf, UInt32 inLength, void *outBuf, UInt32 *outLength, UInt32
	*numSentences);
OSStatus FBCSummarizeCFString(CFStringRef inString, CFStringRef *outString, UInt32 *numSentences);
OSStatus FBCGetSummaryOfCFString(CFStringRef inString, FBCSummaryRef *summary);
OSStatus FBCGetSummarySentenceCount(FBCSummaryRef summary, UInt32 *numSentences);
OSStatus FBCGetSummarySentences(FBCSummaryRef summary, CFStringRef *outString, UInt32 *numSentences,
	Boolean paragraphs);
OSStatus FBCDisposeSummary(FBCSummaryRef summary);
OSErr FBCReleaseSessionHits(FBCSearchSession theSession);
OSErr FBCDestroySearchSession(FBCSearchSession theSession);
OSErr FBCIndexItems(FSSpecArrayPtr theItems, UInt32 itemCount);
OSErr FBCIndexItemsInLanguages(FSSpecArrayPtr theItems, UInt32 itemCount, UInt32 languageHighBits, UInt32
	languageLowBits);
OSErr FBCFindIndexFileFolderForFolder(const FSRef *inFolder, FSRef *outFolder);
OSErr FBCDeleteIndexFileForFolder(const FSRef *folder);
OSErr FBCGetMatchedWords(FBCSearchSession theSession, UInt32 hitNumber, UInt32 *wordCount, FBCWordList
	*list);
OSErr FBCGetTopicWords(FBCSearchSession theSession, UInt32 hitNumber, UInt32 *wordCount, FBCWordList
	*list);
OSErr FBCDestroyWordList(FBCWordList theList, UInt32 wordCount);

#ifdef __cplusplus
}
#endif
#endif

#endif
