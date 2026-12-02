// Copyright (C) 2026 Lubos Dolezel
//
// File Manager catalog search: FSCatalogSearch, PBCatalogSearchSync/Async and the old PBCatSearchSync/Async, with
// the parameter block calls of the iterator that go with them (PBOpenIteratorSync, PBGetCatalogInfoBulkSync,
// PBCloseIteratorSync). The startup volume is an APFS one, which has no catalog search: the volume parameters say
// so and every search fails (a QUIRK, observed on macOS 10.14.4: errFSOperationNotSupported for the new calls,
// paramErr for the old ones). The search constants are those of Files.h.
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <time.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static int g_completions;
static void completion(void *pb)
{
	(void) pb;
	g_completions++;
}

// Waits (up to three seconds) for an asynchronous call that was left pending (ioResult 1)
static void wait_result(volatile OSErr *result)
{
	for (int i = 0; i < 300 && *result == 1; i++) {
		struct timespec ts = { 0, 10 * 1000 * 1000 };
		nanosleep(&ts, NULL);
	}
}

int main(void)
{
	setbuf(stdout, NULL);
	char dir[] = "/tmp/darling-catsearch-XXXXXX";
	if (!mkdtemp(dir)) {
		printf("FAIL: no scratch directory\n");
		return 2;
	}
	const char *files[] = { "alpha.txt", "alphabet.dat", "beta.txt" };
	for (int i = 0; i < 3; i++) {
		char path[512];
		snprintf(path, sizeof path, "%s/%s", dir, files[i]);
		close(open(path, O_CREAT | O_WRONLY, 0644));
	}
	char path[512];
	snprintf(path, sizeof path, "%s/alphadir", dir);
	mkdir(path, 0755);

	FSRef folder, root;
	FSCatalogInfo info;
	CHECK(FSPathMakeRef((const UInt8 *) dir, &folder, NULL) == noErr);
	CHECK(FSGetCatalogInfo(&folder, kFSCatInfoVolume, &info, NULL, NULL, NULL) == noErr);
	FSVolumeRefNum volume = info.volume;
	CHECK(FSGetVolumeInfo(volume, 0, NULL, kFSVolInfoNone, NULL, NULL, &root) == noErr);

	// The constants
	CHECK(fsSBPartialName == 1 && fsSBFullName == 2 && fsSBNegate == 0x4000 && fsSBNodeID == 0x8000);
	CHECK(fsSBAttributeModDate == 0x10000 && fsSBGroupID == 0x400000 && fsSBSkipPackageContents == 0x80000);
	CHECK(fsSBPartialNameBit == 0 && fsSBNegateBit == 14 && fsSBNodeIDBit == 15 && fsSBGroupIDBit == 22);
	CHECK(bHasCatSearch == 7 && bSupportsFSCatalogSearch == 2);

	// The volume has no catalog search
	GetVolParmsInfoBuffer parms;
	memset(&parms, 0, sizeof parms);
	CHECK(FSGetVolumeParms(volume, &parms, sizeof parms) == noErr);
	CHECK(((parms.vMAttrib >> bHasCatSearch) & 1) == 0);
	CHECK(((parms.vMExtendedAttributes >> bSupportsFSCatalogSearch) & 1) == 0);

	// FSCatalogSearch: not supported, with the outputs cleared, for flat iterators, closed ones and any criteria
	UniChar name[5] = { 'a', 'l', 'p', 'h', 'a' };
	FSSearchParams criteria;
	memset(&criteria, 0, sizeof criteria);
	criteria.searchBits = fsSBPartialName;
	criteria.searchNameLength = 5;
	criteria.searchName = name;
	FSRef refs[8];
	HFSUniStr255 names[8];
	FSIterator iterator = NULL;
	CHECK(FSOpenIterator(&root, kFSIterateFlat, &iterator) == noErr);
	ItemCount actual = 7;
	Boolean changed = true;
	CHECK(FSCatalogSearch(iterator, &criteria, 8, &actual, &changed, kFSCatInfoNone, NULL, refs, NULL, names) == errFSOperationNotSupported);
	CHECK(actual == 0 && changed == false);
	criteria.searchBits = 0;
	actual = 7;
	CHECK(FSCatalogSearch(iterator, &criteria, 8, &actual, &changed, kFSCatInfoNone, NULL, refs, NULL, names) == errFSOperationNotSupported);
	CHECK(actual == 0);
	criteria.searchBits = fsSBFullName | fsSBNegate;
	CHECK(FSCatalogSearch(iterator, &criteria, 0, &actual, &changed, kFSCatInfoNodeID, NULL, NULL, NULL, NULL) == errFSOperationNotSupported);

	// PBCatalogSearchSync and Async
	FSCatalogBulkParam bulk;
	criteria.searchBits = fsSBPartialName;
	memset(&bulk, 0, sizeof bulk);
	bulk.iterator = iterator;
	bulk.maximumItems = 8;
	bulk.refs = refs;
	bulk.names = names;
	bulk.searchParams = &criteria;
	bulk.actualItems = 5;
	CHECK(PBCatalogSearchSync(&bulk) == errFSOperationNotSupported);
	CHECK(bulk.ioResult == errFSOperationNotSupported && bulk.actualItems == 0);
	memset(&bulk, 0, sizeof bulk);
	bulk.iterator = iterator;
	bulk.maximumItems = 8;
	bulk.refs = refs;
	bulk.searchParams = &criteria;
	bulk.ioCompletion = completion;
	bulk.ioResult = 77;
	g_completions = 0;
	PBCatalogSearchAsync(&bulk);
	wait_result(&bulk.ioResult);
	CHECK(bulk.ioResult == errFSOperationNotSupported || bulk.ioResult == 1);
	CHECK(FSCloseIterator(iterator) == noErr);
	// a closed iterator makes no difference
	actual = 7;
	CHECK(FSCatalogSearch(iterator, &criteria, 8, &actual, &changed, kFSCatInfoNone, NULL, refs, NULL, names) == errFSOperationNotSupported);

	// PBCatSearchSync: paramErr for any request, nothing found
	CSParam search;
	CInfoPBRec info1, info2;
	FSSpec matches[8];
	Str255 partial = { 5, 'a', 'l', 'p', 'h', 'a' };
	memset(&search, 0, sizeof search);
	memset(&info1, 0, sizeof info1);
	memset(&info2, 0, sizeof info2);
	info1.hFileInfo.ioNamePtr = partial;
	search.ioVRefNum = volume;
	search.ioMatchPtr = matches;
	search.ioReqMatchCount = 8;
	search.ioActMatchCount = 3;
	search.ioSearchBits = fsSBPartialName;
	search.ioSearchInfo1 = &info1;
	search.ioSearchInfo2 = &info2;
	CHECK(PBCatSearchSync(&search) == paramErr);
	CHECK(search.ioResult == paramErr && search.ioActMatchCount == 0);
	search.ioSearchBits = 0;
	CHECK(PBCatSearchSync(&search) == paramErr);
	search.ioSearchBits = fsSBPartialName;
	search.ioReqMatchCount = 0;
	CHECK(PBCatSearchSync(&search) == paramErr);
	search.ioReqMatchCount = 8;
	search.ioVRefNum = 12345;
	CHECK(PBCatSearchSync(&search) == paramErr);
	search.ioVRefNum = volume;
	// the Async form: a result (paramErr) and, where it runs a completion routine, the routine
	search.ioCompletion = (IOCompletionUPP) completion;
	search.ioResult = 77;
	g_completions = 0;
	OSErr started = PBCatSearchAsync(&search);
	wait_result(&search.ioResult);
	CHECK(started == noErr || started == paramErr);
	CHECK(search.ioResult == paramErr || search.ioResult == 1);

	// The parameter block calls of the iterator
	memset(&bulk, 0, sizeof bulk);
	bulk.container = &folder;
	bulk.iteratorFlags = kFSIterateFlat;
	CHECK(PBOpenIteratorSync(&bulk) == noErr && bulk.ioResult == noErr && bulk.iterator != NULL);
	FSCatalogInfo infos[8];
	bulk.maximumItems = 8;
	bulk.whichInfo = kFSCatInfoNodeFlags;
	bulk.catalogInfo = infos;
	bulk.refs = refs;
	bulk.names = names;
	// fewer items than asked for: they are returned together with errFSNoMoreItems
	OSErr err = PBGetCatalogInfoBulkSync(&bulk);
	CHECK(err == errFSNoMoreItems && bulk.ioResult == errFSNoMoreItems && bulk.actualItems == 4);
	int directories = 0;
	for (ItemCount i = 0; i < bulk.actualItems; i++)
		directories += (infos[i].nodeFlags & kFSNodeIsDirectoryMask) != 0;
	CHECK(directories == 1);
	CHECK(PBCloseIteratorSync(&bulk) == noErr && bulk.ioResult == noErr);
	CHECK(PBOpenIteratorSync(NULL) == paramErr);
	CHECK(PBCatalogSearchSync(NULL) == paramErr);

	// remove the scratch files
	for (int i = 0; i < 3; i++) {
		snprintf(path, sizeof path, "%s/%s", dir, files[i]);
		unlink(path);
	}
	snprintf(path, sizeof path, "%s/alphadir", dir);
	rmdir(path);
	rmdir(dir);

	if (g_failures) {
		printf("%d failures\n", g_failures);
		return 1;
	}
	printf("PASS file_manager_catalog_search\n");
	return 0;
}
