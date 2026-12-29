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

#include <FindByContent/FindByContent.h>

#if !__LP64__

#include <CarbonCore/MixedModeCallable.h>
#include <SearchKit/SearchKit.h>
#include <limits.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <unistd.h>

struct OpaqueFBCSearchSession {
	CFMutableSetRef volumes;
	SKSearchResultsRef hits;
	FBCCallbackUPP callback;
	void* callbackData;
	FBCHitTestUPP hitTest;
	void* hitTestData;
	UInt32 maxHitWords;
	Boolean searching;
};

static pthread_mutex_t managerLock = PTHREAD_MUTEX_INITIALIZER;
static FBCCallbackUPP globalCallback;
static void* globalCallbackData;
static const char indexDirectory[] = ".darling-findbycontent";

FBCCallbackUPP NewFBCCallbackUPP(FBCCallbackProcPtr userRoutine) { return userRoutine; }
FBCHitTestUPP NewFBCHitTestUPP(FBCHitTestProcPtr userRoutine) { return userRoutine; }
void DisposeFBCCallbackUPP(FBCCallbackUPP userUPP) {}
void DisposeFBCHitTestUPP(FBCHitTestUPP userUPP) {}

Boolean InvokeFBCCallbackUPP(UInt16 phase, float percentDone, void* data, FBCCallbackUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(phase, percentDone, data);
}

Boolean InvokeFBCHitTestUPP(const FSRef* theFile, void* data, FBCHitTestUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(theFile, data);
}

void FBCSetCallback(FBCCallbackUPP fn, void* data)
{
	pthread_mutex_lock(&managerLock);
	globalCallback = fn;
	globalCallbackData = data;
	pthread_mutex_unlock(&managerLock);
}

void FBCSetSessionCallback(FBCSearchSession searchSession, FBCCallbackUPP fn, void* data)
{
	if (searchSession) {
		searchSession->callback = fn;
		searchSession->callbackData = data;
	}
}

void FBCSetSessionHitTest(FBCSearchSession theSession, FBCHitTestUPP fn, void* data)
{
	if (theSession) {
		theSession->hitTest = fn;
		theSession->hitTestData = data;
	}
}

void FBCSetHeapReservation(UInt32 bytes)
{
	// Search Kit manages its own allocations and has no separate search heap to reserve.
}

static OSErr pathForFolder(const FSRef* folder, char path[PATH_MAX], Boolean indexFile)
{
	if (!folder)
		return kFBCbadParam;
	OSErr status = FSRefMakePath(folder, (UInt8*) path, PATH_MAX);
	if (status != noErr)
		return status;
	size_t length = strlen(path);
	// GUESS: Keep the Search Kit index in a private directory on the indexed volume.
	const char* name = indexFile ? "/index" : "";
	if (length + sizeof(indexDirectory) + strlen(name) >= PATH_MAX)
		return bdNamErr;
	path[length++] = '/';
	memcpy(path + length, indexDirectory, sizeof(indexDirectory));
	strcpy(path + length + sizeof(indexDirectory) - 1, name);
	return noErr;
}

static OSErr pathForVolume(SInt16 volume, char path[PATH_MAX], Boolean indexFile)
{
	FSRef root;
	OSErr status = FSGetVolumeInfo(volume, 0, NULL, kFSVolInfoNone, NULL, NULL, &root);
	return status == noErr ? pathForFolder(&root, path, indexFile) : status;
}

Boolean FBCVolumeIsRemote(SInt16 theVRefNum)
{
	FSRef root;
	char path[PATH_MAX];
	struct statfs fs;
	return FSGetVolumeInfo(theVRefNum, 0, NULL, kFSVolInfoNone, NULL, NULL, &root) == noErr &&
		FSRefMakePath(&root, (UInt8*) path, sizeof(path)) == noErr && statfs(path, &fs) == 0 &&
		!(fs.f_flags & MNT_LOCAL);
}

static OSErr statIndex(SInt16 volume, struct stat* info)
{
	char path[PATH_MAX];
	OSErr status = pathForVolume(volume, path, true);
	if (status != noErr)
		return status;
	return stat(path, info) == 0 && S_ISREG(info->st_mode) ? noErr : kFBCindexNotFound;
}

Boolean FBCVolumeIsIndexed(SInt16 theVRefNum)
{
	struct stat info;
	return statIndex(theVRefNum, &info) == noErr;
}

OSErr FBCVolumeIndexTimeStamp(SInt16 theVRefNum, UInt32* timeStamp)
{
	if (!timeStamp)
		return kFBCbadParam;
	struct stat info;
	OSErr status = statIndex(theVRefNum, &info);
	if (status == noErr)
		*timeStamp = (UInt32) ((int64_t) info.st_mtime + 2082844800LL);
	return status;
}

OSErr FBCVolumeIndexPhysicalSize(SInt16 theVRefNum, UInt32* size)
{
	if (!size)
		return kFBCbadParam;
	struct stat info;
	OSErr status = statIndex(theVRefNum, &info);
	if (status == noErr)
		*size = info.st_size > UINT32_MAX ? UINT32_MAX : (UInt32) info.st_size;
	return status;
}

OSErr FBCCreateSearchSession(FBCSearchSession* searchSession)
{
	if (!searchSession)
		return kFBCbadParam;
	*searchSession = NULL;
	FBCSearchSession session = calloc(1, sizeof(*session));
	if (!session)
		return kFBCallocFailed;
	session->volumes = CFSetCreateMutable(NULL, 0, &kCFTypeSetCallBacks);
	if (!session->volumes) {
		free(session);
		return kFBCallocFailed;
	}
	pthread_mutex_lock(&managerLock);
	session->callback = globalCallback;
	session->callbackData = globalCallbackData;
	pthread_mutex_unlock(&managerLock);
	*searchSession = session;
	return noErr;
}

OSErr FBCCloneSearchSession(FBCSearchSession original, FBCSearchSession* clone)
{
	if (!original || !clone)
		return kFBCbadParam;
	*clone = NULL;
	FBCSearchSession copy = calloc(1, sizeof(*copy));
	if (!copy)
		return kFBCallocFailed;
	*copy = *original;
	copy->volumes = CFSetCreateMutableCopy(NULL, 0, original->volumes);
	copy->searching = false;
	if (copy->volumes == NULL) {
		free(copy);
		return kFBCallocFailed;
	}
	if (copy->hits) CFRetain(copy->hits);
	*clone = copy;
	return noErr;
}

OSErr FBCReleaseSessionHits(FBCSearchSession theSession)
{
	if (!theSession)
		return kFBCbadSearchSession;
	if (theSession->searching)
		return kFBCillegalSessionChange;
	if (theSession->hits) {
		CFRelease(theSession->hits);
		theSession->hits = NULL;
	}
	return noErr;
}

OSErr FBCDestroySearchSession(FBCSearchSession theSession)
{
	OSErr status = FBCReleaseSessionHits(theSession);
	if (status != noErr)
		return status;
	CFRelease(theSession->volumes);
	free(theSession);
	return noErr;
}

static OSErr addVolume(CFMutableSetRef set, SInt16 volume)
{
	CFNumberRef value = CFNumberCreate(NULL, kCFNumberSInt16Type, &volume);
	if (!value)
		return kFBCallocFailed;
	CFSetAddValue(set, value);
	CFRelease(value);
	return noErr;
}

OSErr FBCAddAllVolumesToSession(FBCSearchSession theSession, Boolean includeRemote)
{
	if (!theSession)
		return kFBCbadSearchSession;
	if (theSession->searching)
		return kFBCillegalSessionChange;
	CFMutableSetRef volumes = CFSetCreateMutableCopy(NULL, 0, theSession->volumes);
	if (!volumes)
		return kFBCallocFailed;
	OSErr status = noErr;
	for (ItemCount i = 1; i <= UINT16_MAX; ++i) {
		SInt16 volume;
		if (FSGetVolumeInfo(0, i, &volume, kFSVolInfoNone, NULL, NULL, NULL) != noErr)
			break;
		if (FBCVolumeIsIndexed(volume) && (includeRemote || !FBCVolumeIsRemote(volume))) {
			status = addVolume(volumes, volume);
			if (status != noErr)
				break;
		}
	}
	if (status == noErr) {
		CFRelease(theSession->volumes);
		theSession->volumes = volumes;
	} else {
		CFRelease(volumes);
	}
	return status;
}

OSErr FBCSetSessionVolumes(FBCSearchSession theSession, const SInt16 vRefNums[], UInt16 numVolumes)
{
	if (!theSession)
		return kFBCbadSearchSession;
	if (theSession->searching)
		return kFBCillegalSessionChange;
	if (!vRefNums && numVolumes)
		return kFBCbadParam;
	CFMutableSetRef volumes = CFSetCreateMutable(NULL, 0, &kCFTypeSetCallBacks);
	if (!volumes)
		return kFBCallocFailed;
	for (UInt16 i = 0; i < numVolumes; ++i) {
		OSErr status = FBCVolumeIsIndexed(vRefNums[i]) ? addVolume(volumes, vRefNums[i]) : kFBCindexNotFound;
		if (status != noErr) {
			CFRelease(volumes);
			return status;
		}
	}
	CFRelease(theSession->volumes);
	theSession->volumes = volumes;
	return noErr;
}

OSErr FBCAddVolumeToSession(FBCSearchSession theSession, SInt16 vRefNum)
{
	if (!theSession)
		return kFBCbadSearchSession;
	if (theSession->searching)
		return kFBCillegalSessionChange;
	return FBCVolumeIsIndexed(vRefNum) ? addVolume(theSession->volumes, vRefNum) : kFBCindexNotFound;
}

OSErr FBCRemoveVolumeFromSession(FBCSearchSession theSession, SInt16 vRefNum)
{
	if (!theSession)
		return kFBCbadSearchSession;
	if (theSession->searching)
		return kFBCillegalSessionChange;
	CFNumberRef value = CFNumberCreate(NULL, kCFNumberSInt16Type, &vRefNum);
	if (!value)
		return kFBCallocFailed;
	CFSetRemoveValue(theSession->volumes, value);
	CFRelease(value);
	return noErr;
}

OSErr FBCGetSessionVolumeCount(FBCSearchSession theSession, UInt16* count)
{
	if (!theSession)
		return kFBCbadSearchSession;
	if (!count)
		return kFBCbadParam;
	*count = CFSetGetCount(theSession->volumes);
	return noErr;
}

typedef struct VolumeList {
	SInt16* values;
	size_t count;
} VolumeList;

static void appendVolume(const void* value, void* info)
{
	VolumeList* list = info;
	CFNumberGetValue(value, kCFNumberSInt16Type, &list->values[list->count++]);
}

OSErr FBCGetSessionVolumes(FBCSearchSession theSession, SInt16 vRefNums[], UInt16* numVolumes)
{
	if (!theSession)
		return kFBCbadSearchSession;
	if (!numVolumes)
		return kFBCbadParam;
	UInt16 capacity = *numVolumes;
	*numVolumes = CFSetGetCount(theSession->volumes);
	if (!vRefNums)
		return noErr;
	if (capacity < *numVolumes)
		return kFBCbadParam;
	VolumeList list = { vRefNums, 0 };
	CFSetApplyFunction(theSession->volumes, appendVolume, &list);
	return noErr;
}

static CFURLRef URLForVolume(SInt16 volume)
{
	char path[PATH_MAX];
	if (pathForVolume(volume, path, true) != noErr)
		return NULL;
	return CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8*) path, strlen(path), false);
}

static void appendIndex(const void* value, void* context)
{
	SInt16 volume;
	if (!CFNumberGetValue(value, kCFNumberSInt16Type, &volume))
		return;
	CFURLRef url = URLForVolume(volume);
	if (url) {
		SKIndexRef index = SKIndexOpenWithURL(url, NULL, false);
		if (index) {
			CFArrayAppendValue(context, index);
			CFRelease(index);
		}
		CFRelease(url);
	}
}

typedef struct SearchFilter {
	FBCSearchSession session;
	CFArrayRef paths;
} SearchFilter;

static Boolean filterDocument(SKIndexRef index, SKDocumentRef document, void* context)
{
	SearchFilter* filter = context;
	CFURLRef url = SKDocumentCopyURL(document);
	if (!url)
		return false;
	char path[PATH_MAX];
	Boolean found = CFURLGetFileSystemRepresentation(url, true, (UInt8*) path, sizeof(path));
	CFRelease(url);
	CFIndex count = CFArrayGetCount(filter->paths);
	if (found && count) {
		found = false;
		for (CFIndex i = 0; i < count; ++i) {
			CFDataRef prefix = CFArrayGetValueAtIndex(filter->paths, i);
			size_t length = CFDataGetLength(prefix);
			if (strlen(path) >= length && memcmp(path, CFDataGetBytePtr(prefix), length) == 0 &&
				(path[length] == '/' || path[length] == 0 || path[length - 1] == '/')) {
				found = true;
				break;
			}
		}
	}
	if (found && filter->session->hitTest) {
		FSRef ref;
		found = FSPathMakeRef((const UInt8*) path, &ref, NULL) == noErr &&
			InvokeFBCHitTestUPP(&ref, filter->session->hitTestData, filter->session->hitTest);
	}
	return found;
}

static CFArrayRef copyTargetPaths(const FSSpec targets[], UInt32 count)
{
	if (count && !targets)
		return NULL;
	CFMutableArrayRef paths = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
	if (!paths)
		return NULL;
	for (UInt32 i = 0; i < count; ++i) {
		FSRef ref;
		char path[PATH_MAX];
		if (FSpMakeFSRef(&targets[i], &ref) != noErr || FSRefMakePath(&ref, (UInt8*) path, sizeof(path)) != noErr) {
			CFRelease(paths);
			return NULL;
		}
		CFDataRef value = CFDataCreate(NULL, (const UInt8*) path, strlen(path));
		if (!value) {
			CFRelease(paths);
			return NULL;
		}
		CFArrayAppendValue(paths, value);
		CFRelease(value);
	}
	return paths;
}

static OSErr search(FBCSearchSession session, CFStringRef query, CFArrayRef examples, const FSSpec targets[],
	UInt32 targetCount, UInt32 maxHits, UInt32 maxWords)
{
	if (!session)
		return kFBCbadSearchSession;
	if (session->searching)
		return kFBCillegalSessionChange;
	if ((!query && !examples) || maxHits > LONG_MAX)
		return kFBCbadParam;
	CFArrayRef paths = copyTargetPaths(targets, targetCount);
	if (!paths)
		return kFBCnotAllFoldersSearchable;
	CFMutableArrayRef indexes = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
	if (!indexes) {
		CFRelease(paths);
		return kFBCallocFailed;
	}
	CFSetApplyFunction(session->volumes, appendIndex, indexes);
	SKSearchGroupRef group = CFArrayGetCount(indexes) ? SKSearchGroupCreate(indexes) : NULL;
	CFRelease(indexes);
	if (!group) {
		CFRelease(paths);
		return kFBCnoIndexesFound;
	}

	session->searching = true;
	// GUESS: A true progress callback result requests cancellation.
	Boolean canceled = session->callback &&
		InvokeFBCCallbackUPP(kFBCphSearching, 0.0f, session->callbackData, session->callback);
	SearchFilter filter = { session, paths };
	SKSearchResultsRef result = NULL;
	if (!canceled) {
		result = query ? SKSearchResultsCreateWithQuery(group, query, kSKSearchRanked, maxHits, &filter, filterDocument) :
			SKSearchResultsCreateWithDocuments(group, examples, maxHits, &filter, filterDocument);
		if (session->callback)
			canceled = InvokeFBCCallbackUPP(kFBCphSearching, 100.0f, session->callbackData, session->callback);
	}
	session->searching = false;
	CFRelease(group);
	CFRelease(paths);
	if (canceled) {
		if (result) CFRelease(result);
		return kFBCaccessCanceled;
	}
	if (!result)
		return kFBCsearchFailed;
	FBCReleaseSessionHits(session);
	session->hits = result;
	session->maxHitWords = maxWords;
	return noErr;
}

OSErr FBCDoCFStringSearch(FBCSearchSession theSession, CFStringRef queryString, const FSSpec targetDirs[],
	UInt32 numTargets, UInt32 maxHits, UInt32 maxHitWords)
{
	if (!queryString || CFGetTypeID(queryString) != CFStringGetTypeID())
		return kFBCbadParam;
	return search(theSession, queryString, NULL, targetDirs, numTargets, maxHits, maxHitWords);
}

OSErr FBCDoQuerySearch(FBCSearchSession theSession, char* queryText, const FSSpec targetDirs[],
	UInt32 numTargets, UInt32 maxHits, UInt32 maxHitWords)
{
	if (!queryText)
		return kFBCbadParam;
	CFStringRef query = CFStringCreateWithCString(NULL, queryText, CFStringGetSystemEncoding());
	if (!query)
		return kFBCbadParam;
	OSErr status = FBCDoCFStringSearch(theSession, query, targetDirs, numTargets, maxHits, maxHitWords);
	CFRelease(query);
	return status;
}

static OSErr getHit(FBCSearchSession session, UInt32 hit, SKDocumentRef* document, SKIndexRef* index, float* score)
{
	if (!session)
		return kFBCbadSearchSession;
	// GUESS: FBC indexes the result array from zero.
	if (!session->hits || hit > LONG_MAX ||
		SKSearchResultsGetInfoInRange(session->hits, CFRangeMake(hit, 1), document, index, score) != 1)
		return kFBCnoSuchHit;
	return noErr;
}

OSErr FBCDoExampleSearch(FBCSearchSession theSession, const UInt32* exampleHitNums, UInt32 numExamples,
	const FSSpec targetDirs[], UInt32 numTargets, UInt32 maxHits, UInt32 maxHitWords)
{
	if (!numExamples || !exampleHitNums)
		return kFBCbadParam;
	CFMutableArrayRef examples = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
	if (!examples)
		return kFBCallocFailed;
	OSErr status = noErr;
	for (UInt32 i = 0; i < numExamples; ++i) {
		SKDocumentRef document;
		status = getHit(theSession, exampleHitNums[i], &document, NULL, NULL);
		if (status != noErr)
			break;
		CFArrayAppendValue(examples, document);
	}
	if (status == noErr)
		status = search(theSession, NULL, examples, targetDirs, numTargets, maxHits, maxHitWords);
	CFRelease(examples);
	return status;
}

OSErr FBCBlindExampleSearchWithCallback(const FSSpec files[], UInt32 numExamples, const FSSpec targetDirs[],
	UInt32 numTargets, UInt32 maxHits, UInt32 maxHitWords, Boolean allIndexes, Boolean includeRemote, FBCSearchSession* theSession,
	FBCCallbackUPP callback, void* callbackData, FBCHitTestUPP userHitTest, void* userHitTestData)
{
	if (!theSession || !files || !numExamples)
		return kFBCbadParam;
	OSErr status = FBCCreateSearchSession(theSession);
	if (status != noErr)
		return status;
	FBCSearchSession session = *theSession;
	if (callback) FBCSetSessionCallback(session, callback, callbackData);
	if (userHitTest) FBCSetSessionHitTest(session, userHitTest, userHitTestData);
	CFMutableArrayRef examples = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
	status = examples ? noErr : kFBCallocFailed;
	if (status == noErr && allIndexes)
		status = FBCAddAllVolumesToSession(session, includeRemote);
	for (UInt32 i = 0; i < numExamples && status == noErr; ++i) {
		FSRef ref;
		FSCatalogInfo catalog;
		if (FSpMakeFSRef(&files[i], &ref) != noErr ||
			FSGetCatalogInfo(&ref, kFSCatInfoVolume, &catalog, NULL, NULL, NULL) != noErr) {
			status = kFBCfileNotIndexed;
			break;
		}
		if (!allIndexes)
			status = FBCAddVolumeToSession(session, catalog.volume);
		CFURLRef url = CFURLCreateFromFSRef(NULL, &ref);
		SKDocumentRef document = url ? SKDocumentCreateWithURL(url) : NULL;
		if (url) CFRelease(url);
		if (document) {
			CFArrayAppendValue(examples, document);
			CFRelease(document);
		} else {
			status = kFBCfileNotIndexed;
		}
	}
	if (status == noErr)
		status = search(session, NULL, examples, targetDirs, numTargets, maxHits, maxHitWords);
	if (examples) CFRelease(examples);
	if (status != noErr) {
		FBCDestroySearchSession(session);
		*theSession = NULL;
	}
	return status;
}

OSErr FBCBlindExampleSearch(const FSSpec examples[], UInt32 numExamples, const FSSpec targetDirs[], UInt32 numTargets,
	UInt32 maxHits, UInt32 maxHitWords, Boolean allIndexes, Boolean includeRemote, FBCSearchSession* theSession)
{
	return FBCBlindExampleSearchWithCallback(examples, numExamples, targetDirs, numTargets, maxHits, maxHitWords,
		allIndexes, includeRemote, theSession, NULL, NULL, NULL, NULL);
}

OSErr FBCGetHitCount(FBCSearchSession theSession, UInt32* count)
{
	if (!theSession)
		return kFBCbadSearchSession;
	if (!count)
		return kFBCbadParam;
	*count = theSession->hits ? SKSearchResultsGetCount(theSession->hits) : 0;
	return noErr;
}

OSErr FBCGetHitDocumentRef(FBCSearchSession theSession, UInt32 hitNumber, FSRef* theDocument)
{
	if (!theDocument)
		return kFBCbadParam;
	SKDocumentRef document;
	OSErr status = getHit(theSession, hitNumber, &document, NULL, NULL);
	if (status != noErr)
		return status;
	CFURLRef url = SKDocumentCopyURL(document);
	Boolean valid = url && CFURLGetFSRef(url, theDocument);
	if (url) CFRelease(url);
	return valid ? noErr : fnfErr;
}

OSErr FBCGetHitDocument(FBCSearchSession theSession, UInt32 hitNumber, FSSpec* theDocument)
{
	if (!theDocument)
		return kFBCbadParam;
	FSRef ref;
	OSErr status = FBCGetHitDocumentRef(theSession, hitNumber, &ref);
	return status == noErr ? FSGetCatalogInfo(&ref, kFSCatInfoNone, NULL, NULL, theDocument, NULL) : status;
}

OSErr FBCGetHitScore(FBCSearchSession theSession, UInt32 hitNumber, float* score)
{
	return score ? getHit(theSession, hitNumber, NULL, NULL, score) : kFBCbadParam;
}

OSErr FBCFindIndexFileFolderForFolder(const FSRef* inFolder, FSRef* outFolder)
{
	if (!outFolder)
		return kFBCbadParam;
	char path[PATH_MAX];
	OSErr status = pathForFolder(inFolder, path, false);
	if (status != noErr)
		return status;
	Boolean directory;
	return FSPathMakeRef((const UInt8*) path, outFolder, &directory) == noErr && directory ? noErr : kFBCindexNotFound;
}

OSErr FBCDeleteIndexFileForFolder(const FSRef* folder)
{
	char directory[PATH_MAX];
	OSErr status = pathForFolder(folder, directory, false);
	if (status != noErr)
		return status;
	char path[PATH_MAX];
	status = pathForFolder(folder, path, true);
	if (status != noErr)
		return status;
	pthread_mutex_lock(&managerLock);
	struct stat info;
	if (lstat(directory, &info) != 0 || !S_ISDIR(info.st_mode) ||
		lstat(path, &info) != 0 || !S_ISREG(info.st_mode))
		status = kFBCindexNotFound;
	else if (unlink(path) != 0)
		status = kFBCdeletionFailed;
	pthread_mutex_unlock(&managerLock);
	return status;
}

static OSErr addFile(SKIndexRef index, FSRef* ref)
{
	CFURLRef url = CFURLCreateFromFSRef(NULL, ref);
	if (url) {
		CFURLRef parent = CFURLCreateCopyDeletingLastPathComponent(NULL, url);
		CFStringRef folder = parent ? CFURLCopyLastPathComponent(parent) : NULL;
		Boolean internal = folder && CFEqual(folder, CFSTR(".darling-findbycontent"));
		if (folder) CFRelease(folder);
		if (parent) CFRelease(parent);
		if (internal) {
			// A recursive index should exclude its own backing files.
			CFRelease(url);
			return noErr;
		}
	}
	SKDocumentRef document = url ? SKDocumentCreateWithURL(url) : NULL;
	if (url) CFRelease(url);
	if (!document)
		return kFBCaddDocFailed;
	Boolean ok = SKIndexAddDocument(index, document, NULL, true);
	CFRelease(document);
	return ok ? noErr : kFBCaddDocFailed;
}

static OSErr addTree(SKIndexRef index, FSRef* root)
{
	FSIterator iterator;
	if (FSOpenIterator(root, kFSIterateSubtree, &iterator) != noErr)
		return kFBCindexingFailed;
	OSErr status = noErr;
	for (;;) {
		FSRef ref;
		FSCatalogInfo info;
		ItemCount count = 0;
		OSErr next = FSGetCatalogInfoBulk(iterator, 1, &count, NULL, kFSCatInfoNodeFlags, &info, &ref, NULL, NULL);
		if (count && !(info.nodeFlags & kFSNodeIsDirectoryMask) && addFile(index, &ref) != noErr)
			status = kFBCsomeFilesNotIndexed;
		if (next != noErr || !count)
			break;
	}
	FSCloseIterator(iterator);
	return status;
}

static OSErr indexItem(const FSSpec* item)
{
	FSRef ref;
	FSCatalogInfo info;
	if (FSpMakeFSRef(item, &ref) != noErr ||
		FSGetCatalogInfo(&ref, kFSCatInfoNodeFlags | kFSCatInfoVolume, &info, NULL, NULL, NULL) != noErr)
		return kFBCfileNotIndexed;
	char directory[PATH_MAX];
	OSErr status = pathForVolume(info.volume, directory, false);
	if (status != noErr)
		return status;
	if (mkdir(directory, 0700) != 0) {
		struct stat dir;
		if (lstat(directory, &dir) != 0 || !S_ISDIR(dir.st_mode))
			return kFBCindexCreationFailed;
	}
	CFURLRef url = URLForVolume(info.volume);
	if (!url)
		return kFBCindexCreationFailed;
	char path[PATH_MAX];
	struct stat physical;
	if (!CFURLGetFileSystemRepresentation(url, true, (UInt8*) path, sizeof(path)) ||
		(lstat(path, &physical) == 0 && !S_ISREG(physical.st_mode))) {
		CFRelease(url);
		return kFBCbadIndexFile;
	}
	SKIndexRef index = SKIndexOpenWithURL(url, NULL, true);
	if (!index && !FBCVolumeIsIndexed(info.volume))
		index = SKIndexCreateWithURL(url, CFSTR("Content"), kSKIndexInverted, NULL);
	CFRelease(url);
	if (!index)
		return kFBCindexCreationFailed;
	status = info.nodeFlags & kFSNodeIsDirectoryMask ? addTree(index, &ref) : addFile(index, &ref);
	if (!SKIndexFlush(index) && status == noErr)
		status = kFBCflushFailed;
	SKIndexClose(index);
	CFRelease(index);
	return status;
}

OSErr FBCIndexItems(FSSpecArrayPtr theItems, UInt32 itemCount)
{
	if (!theItems && itemCount)
		return kFBCbadParam;
	OSErr status = noErr;
	pthread_mutex_lock(&managerLock);
	for (UInt32 i = 0; i < itemCount; ++i) {
		OSErr itemStatus = indexItem(&theItems[i]);
		if (itemStatus != noErr)
			status = itemCount == 1 ? itemStatus : kFBCsomeFilesNotIndexed;
	}
	pthread_mutex_unlock(&managerLock);
	return status;
}

OSErr FBCIndexItemsInLanguages(FSSpecArrayPtr theItems, UInt32 itemCount, UInt32 languageHighBits, UInt32 languageLowBits)
{
	// Search Kit exposes the default tokenizer and has no per-document language mask.
	if (languageLowBits || (languageHighBits && languageHighBits != (UInt32) kFBCdefaultLanguagesHighWord))
		return kFBCanalysisNotAvailable;
	return FBCIndexItems(theItems, itemCount);
}

OSErr FBCDestroyWordList(FBCWordList list, UInt32 wordCount)
{
	if (!list && wordCount)
		return kFBCbadParam;
	for (UInt32 i = 0; i < wordCount; ++i)
		free(list[i]);
	free(list);
	return noErr;
}

static OSErr copyWords(CFArrayRef terms, UInt32 maxWords, UInt32* wordCount, FBCWordList* list)
{
	if (!terms)
		return kFBCanalysisNotAvailable;
	CFIndex count = CFArrayGetCount(terms);
	if (maxWords && maxWords < (UInt32) count)
		count = maxWords;
	FBCWordList words = count ? calloc(count, sizeof(*words)) : NULL;
	if (count && !words)
		return kFBCallocFailed;
	for (CFIndex i = 0; i < count; ++i) {
		CFStringRef word = CFArrayGetValueAtIndex(terms, i);
		CFStringEncoding encoding = CFStringGetSystemEncoding();
		CFIndex length = CFStringGetMaximumSizeForEncoding(CFStringGetLength(word), encoding);
		words[i] = length >= 0 && length < LONG_MAX ? malloc(length + 1) : NULL;
		if (!words[i] || !CFStringGetCString(word, words[i], length + 1, encoding)) {
			FBCDestroyWordList(words, i + 1);
			return kFBCanalysisNotAvailable;
		}
	}
	*wordCount = count;
	*list = words;
	return noErr;
}

OSErr FBCGetMatchedWords(FBCSearchSession theSession, UInt32 hitNumber, UInt32* wordCount, FBCWordList* list)
{
	if (!wordCount || !list)
		return kFBCbadParam;
	*wordCount = 0;
	*list = NULL;
	OSErr status = getHit(theSession, hitNumber, NULL, NULL, NULL);
	if (status != noErr)
		return status;
	CFArrayRef terms = SKSearchResultsCopyMatchingTerms(theSession->hits, hitNumber);
	status = copyWords(terms, theSession->maxHitWords, wordCount, list);
	if (terms) CFRelease(terms);
	return status;
}

OSErr FBCGetTopicWords(FBCSearchSession theSession, UInt32 hitNumber, UInt32* wordCount, FBCWordList* list)
{
	if (!wordCount || !list)
		return kFBCbadParam;
	*wordCount = 0;
	*list = NULL;
	OSErr status = getHit(theSession, hitNumber, NULL, NULL, NULL);
	// Search Kit has no topic-word classification. Its complete term list is different.
	return status == noErr ? kFBCanalysisNotAvailable : status;
}

#endif
