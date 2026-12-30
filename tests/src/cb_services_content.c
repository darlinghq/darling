/* Copyright (C) 2026 Lubos Dolezel */

#include <ApplicationServices/ApplicationServices.h>
#include <CoreServices/MDItem.h>
#include <SearchKit/SearchKit.h>
#undef NDEBUG
#include <assert.h>
#include <string.h>

static void testIndex(void)
{
	CFMutableDataRef bytes = CFDataCreateMutable(NULL, 0);
	SKIndexRef index = SKIndexCreateWithMutableData(bytes, CFSTR("Index"), kSKIndexInverted, NULL);
	SKDocumentRef doc = SKDocumentCreate(CFSTR("file"), NULL, CFSTR("A"));
	assert(index && doc);
	assert(SKIndexGetDocumentState(index, doc) == kSKDocumentStateNotIndexed);
	assert(SKIndexAddDocumentWithText(index, doc, CFSTR("one two"), false));
	assert(SKIndexGetDocumentState(index, doc) == kSKDocumentStateAddPending);
	assert(SKIndexFlush(index));
	assert(SKIndexGetDocumentState(index, doc) == kSKDocumentStateIndexed);
	SKDocumentID id = SKIndexGetDocumentID(index, doc);
	SKDocumentRef copy = SKIndexCopyDocumentForDocumentID(index, id);
	assert(copy && CFEqual(copy, doc));
	CFRelease(copy);
	assert(SKIndexRemoveDocument(index, doc));
	assert(SKIndexGetDocumentState(index, doc) == kSKDocumentStateNotIndexed);
	assert(SKIndexFlush(index));
	assert(SKIndexCopyDocumentForDocumentID(index, id) == NULL);
	assert(SKIndexCopyDocumentForDocumentID(index, 0) == NULL);
	CFRelease(doc);
	SKIndexClose(index);
#if defined(DARLING)
	CFRelease(index);
#endif
	CFRelease(bytes);
}

static void testMetadata(void)
{
	MDItemRef item = MDItemCreate(NULL, CFSTR("/"));
	assert(item);
	const void* key = kMDItemFSName;
	CFArrayRef keys = CFArrayCreate(NULL, &key, 1, &kCFTypeArrayCallBacks);
	CFDictionaryRef direct = MDItemCopyAttributes(item, keys);
	CFDictionaryRef ellipsis = __MDItemCopyAttributesEllipsis1(item, kMDItemFSName, NULL);
	assert(direct && ellipsis && CFEqual(direct, ellipsis));
	CFRelease(ellipsis);
	CFRelease(direct);
	CFRelease(keys);
	CFRelease(item);
}

#if !__LP64__

static Boolean progress(UInt16 phase, float fraction, void* context)
{
	assert(phase == kFBCphSearching && fraction == 0.0f);
	return *(Boolean*) context;
}

static Boolean testHit(const FSRef* ref, void* context)
{
	return ref == context;
}

static void testFindByContent(void)
{
	const CFStringRef text = CFSTR("One sentence. Another sentence.");
	FBCSummaryRef summary;
	UInt32 count;
	assert(FBCGetSummaryOfCFString(text, &summary) == noErr);
	assert(FBCGetSummarySentenceCount(summary, &count) == noErr && count == 2);
	// SearchKit does not rank sentences yet, so no summary comes out and the calls say so.
	count = 1;
	CFStringRef result = NULL;
	assert(FBCGetSummarySentences(summary, &result, &count, false) == kFBCsummarizationFailed && !result);
	assert(FBCDisposeSummary(summary) == noErr);
	assert(FBCSummarizeCFString(text, &result, &count) == kFBCsummarizationFailed && !result);
	char bytes[128];
	UInt32 length = sizeof(bytes);
	assert(FBCSummarize("One sentence.", 13, bytes, &length, &count) == kFBCsummarizationFailed);

	Boolean cancel = true;
	FSRef ref;
	FBCCallbackUPP callback = NewFBCCallbackUPP(progress);
	FBCHitTestUPP filter = NewFBCHitTestUPP(testHit);
	assert(InvokeFBCCallbackUPP(kFBCphSearching, 0.0f, &cancel, callback));
	assert(InvokeFBCHitTestUPP(&ref, &ref, filter));
	FBCSetCallback(callback, &cancel);
	FBCSearchSession session, clone;
	assert(FBCCreateSearchSession(&session) == noErr);
	FBCSetSessionCallback(session, callback, &cancel);
	FBCSetSessionHitTest(session, filter, &ref);
	assert(FBCSetSessionVolumes(session, NULL, 0) == noErr);
	assert(FBCCloneSearchSession(session, &clone) == noErr);
	assert(FBCGetHitCount(clone, &count) == noErr && count == 0);
	UInt16 volumes;
	assert(FBCGetSessionVolumeCount(clone, &volumes) == noErr && volumes == 0);
	SInt16 volume = 0;
	assert(FBCGetSessionVolumes(clone, &volume, &volumes) == noErr);
	(void) FBCVolumeIsIndexed(volume);
	(void) FBCVolumeIsRemote(volume);
	UInt32 info;
	(void) FBCVolumeIndexTimeStamp(volume, &info);
	(void) FBCVolumeIndexPhysicalSize(volume, &info);
	(void) FBCAddAllVolumesToSession(clone, false);
	(void) FBCAddVolumeToSession(clone, volume);
	(void) FBCRemoveVolumeFromSession(clone, volume);
	(void) FBCDoQuerySearch(session, "word", NULL, 0, 4, 4);
	(void) FBCDoCFStringSearch(session, CFSTR("word"), NULL, 0, 4, 4);
	UInt32 hit = 0;
	assert(FBCDoExampleSearch(session, &hit, 1, NULL, 0, 4, 4) != noErr);
	assert(FBCBlindExampleSearch(NULL, 1, NULL, 0, 4, 4, false, false, NULL) != noErr);
	assert(FBCBlindExampleSearchWithCallback(NULL, 1, NULL, 0, 4, 4, false, false,
		NULL, callback, &cancel, filter, &ref) != noErr);
	FSSpec spec;
	float score;
	assert(FBCGetHitDocument(session, 0, &spec) != noErr);
	assert(FBCGetHitDocumentRef(session, 0, &ref) != noErr);
	assert(FBCGetHitScore(session, 0, &score) != noErr);
	FBCWordList words;
	assert(FBCGetMatchedWords(session, 0, &count, &words) != noErr);
	assert(FBCGetTopicWords(session, 0, &count, &words) != noErr);
	(void) FBCDestroyWordList(NULL, 0);
	(void) FBCIndexItems(NULL, 0);
	(void) FBCIndexItemsInLanguages(NULL, 0, kFBCdefaultLanguagesHighWord, 0);
	assert(FBCFindIndexFileFolderForFolder(NULL, &ref) != noErr);
	assert(FBCDeleteIndexFileForFolder(NULL) != noErr);
	FBCSetHeapReservation(0);
	assert(FBCReleaseSessionHits(clone) == noErr);
	assert(FBCDestroySearchSession(clone) == noErr);
	assert(FBCDestroySearchSession(session) == noErr);
	FBCSetCallback(NULL, NULL);
	DisposeFBCHitTestUPP(filter);
	DisposeFBCCallbackUPP(callback);
}

static void testProcesses(void)
{
	ProcessSerialNumber plain, alternate;
	assert(GetCurrentProcess(&plain) == noErr);
	assert(MacGetCurrentProcess(&alternate) == noErr);
	assert(plain.highLongOfPSN == alternate.highLongOfPSN && plain.lowLongOfPSN == alternate.lowLongOfPSN);
}

// Mac OS X 10.14.4 returns unimpErr for the first and last call here; the documented behaviour of earlier
// systems is what is tested, so 10.14 does not pass this part.
static void testLaunchServicesLifetime(void)
{
	assert(LSInit(kLSInitializeDefaults) == noErr);
	assert(LSInit(0) == noErr);
	assert(LSTerm() == noErr);
}

#endif

int main(void)
{
	testIndex();
	testMetadata();
#if !__LP64__
	testFindByContent();
	testProcesses();
	testLaunchServicesLifetime();
#endif
	return 0;
}
