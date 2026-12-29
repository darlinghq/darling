// Copyright (C) 2026 Lubos Dolezel

#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <unistd.h>

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d: %s\n", __LINE__, #test); return 1; } } while (0)

static unsigned completions;

static void finished(ParmBlkPtr request)
{
	__atomic_add_fetch(&completions, 1, __ATOMIC_RELEASE);
}

static Boolean completed(unsigned expected)
{
	for (unsigned i = 0; i < 500 && __atomic_load_n(&completions, __ATOMIC_ACQUIRE) < expected; ++i)
		usleep(10000);
	return __atomic_load_n(&completions, __ATOMIC_ACQUIRE) == expected;
}

static FSRefParam nested;
static OSErr waited = 1;

// Waits, from a completion routine, for a request that the routine itself has made
static void finishedAndWaits(ParmBlkPtr request)
{
	PBCompareFSRefsAsync(&nested);
	PBWaitIOComplete((ParmBlkPtr) &nested, 5000);
	waited = nested.ioResult;
	finished(request);
}

#define COMPARE(block, result, sync_call, async_call) \
	do { \
		__typeof__(block) original = block; \
		OSErr expected = sync_call; \
		block = original; \
		unsigned prior = __atomic_load_n(&completions, __ATOMIC_ACQUIRE); \
		async_call; \
		CHECK(completed(prior + 1) && (result) == expected); \
	} while (0)

int main(void)
{
	IOCompletionUPP upp = NewIOCompletionUPP(finished);
	Str255 name = {6, 'n', 'e', 'i', 't', 'h', 'r'};
	FSRef root, ref;
	CHECK(FSPathMakeRef((const UInt8*) "/", &root, NULL) == noErr);
	FSRefParam modern = {0};
	modern.ioVRefNum = -32767;
	modern.ioNamePtr = name;
	modern.newRef = &ref;
	modern.ioCompletion = upp;
	COMPARE(modern, modern.ioResult, PBMakeFSRefSync(&modern), PBMakeFSRefAsync(&modern));
	modern.ref = &root;
	modern.parentRef = &root;
	modern.newRef = NULL;
	COMPARE(modern, modern.ioResult, PBCompareFSRefsSync(&modern), PBCompareFSRefsAsync(&modern));
	COMPARE(modern, modern.ioResult, PBExchangeObjectsSync(&modern), PBExchangeObjectsAsync(&modern));
	modern.ref = NULL;
	COMPARE(modern, modern.ioResult, PBGetCatalogInfoSync(&modern), PBGetCatalogInfoAsync(&modern));
	COMPARE(modern, modern.ioResult, PBSetCatalogInfoSync(&modern), PBSetCatalogInfoAsync(&modern));

	ParamBlockRec ordinary = {0};
	ordinary.ioParam.ioRefNum = -1;
	ordinary.ioParam.ioVRefNum = -32767;
	ordinary.ioParam.ioCompletion = upp;
	COMPARE(ordinary, ordinary.ioParam.ioResult, PBFlushVolSync(&ordinary), PBFlushVolAsync(&ordinary));
	COMPARE(ordinary, ordinary.ioParam.ioResult, PBAllocateSync(&ordinary), PBAllocateAsync(&ordinary));
	COMPARE(ordinary, ordinary.ioParam.ioResult, PBLockRangeSync(&ordinary), PBLockRangeAsync(&ordinary));
	COMPARE(ordinary, ordinary.ioParam.ioResult, PBUnlockRangeSync(&ordinary), PBUnlockRangeAsync(&ordinary));
	COMPARE(ordinary, ordinary.ioParam.ioResult, PBAllocContigSync(&ordinary), PBAllocContigAsync(&ordinary));

	HParamBlockRec hfs = {0};
	hfs.ioParam.ioVRefNum = -32767;
	hfs.ioParam.ioNamePtr = name;
	hfs.ioParam.ioCompletion = upp;
	COMPARE(hfs, hfs.ioParam.ioResult, PBHGetVolParmsSync(&hfs), PBHGetVolParmsAsync(&hfs));
	COMPARE(hfs, hfs.ioParam.ioResult, PBHOpenDenySync(&hfs), PBHOpenDenyAsync(&hfs));
	COMPARE(hfs, hfs.ioParam.ioResult, PBHOpenRFDenySync(&hfs), PBHOpenRFDenyAsync(&hfs));
	COMPARE(hfs, hfs.ioParam.ioResult, PBHGetDirAccessSync(&hfs), PBHGetDirAccessAsync(&hfs));
	COMPARE(hfs, hfs.ioParam.ioResult, PBHSetDirAccessSync(&hfs), PBHSetDirAccessAsync(&hfs));
	COMPARE(hfs, hfs.ioParam.ioResult, PBHMapIDSync(&hfs), PBHMapIDAsync(&hfs));
	COMPARE(hfs, hfs.ioParam.ioResult, PBHMapNameSync(&hfs), PBHMapNameAsync(&hfs));
	COMPARE(hfs, hfs.ioParam.ioResult, PBHCopyFileSync(&hfs), PBHCopyFileAsync(&hfs));
	COMPARE(hfs, hfs.ioParam.ioResult, PBCreateFileIDRefSync(&hfs), PBCreateFileIDRefAsync(&hfs));
	COMPARE(hfs, hfs.ioParam.ioResult, PBResolveFileIDRefSync(&hfs), PBResolveFileIDRefAsync(&hfs));
	COMPARE(hfs, hfs.ioParam.ioResult, PBDeleteFileIDRefSync(&hfs), PBDeleteFileIDRefAsync(&hfs));
	COMPARE(hfs, hfs.ioParam.ioResult, PBDirCreateSync(&hfs), PBDirCreateAsync(&hfs));
	COMPARE(hfs, hfs.ioParam.ioResult, PBHGetVInfoSync(&hfs), PBHGetVInfoAsync(&hfs));
	COMPARE(hfs, hfs.ioParam.ioResult, PBHOpenSync(&hfs), PBHOpenAsync(&hfs));
	COMPARE(hfs, hfs.ioParam.ioResult, PBHOpenRFSync(&hfs), PBHOpenRFAsync(&hfs));
	COMPARE(hfs, hfs.ioParam.ioResult, PBHOpenDFSync(&hfs), PBHOpenDFAsync(&hfs));
	COMPARE(hfs, hfs.ioParam.ioResult, PBHCreateSync(&hfs), PBHCreateAsync(&hfs));
	COMPARE(hfs, hfs.ioParam.ioResult, PBHDeleteSync(&hfs), PBHDeleteAsync(&hfs));
	COMPARE(hfs, hfs.ioParam.ioResult, PBHRenameSync(&hfs), PBHRenameAsync(&hfs));
	COMPARE(hfs, hfs.ioParam.ioResult, PBHRstFLockSync(&hfs), PBHRstFLockAsync(&hfs));
	COMPARE(hfs, hfs.ioParam.ioResult, PBHSetFLockSync(&hfs), PBHSetFLockAsync(&hfs));
	COMPARE(hfs, hfs.ioParam.ioResult, PBHGetFInfoSync(&hfs), PBHGetFInfoAsync(&hfs));
	COMPARE(hfs, hfs.ioParam.ioResult, PBHSetFInfoSync(&hfs), PBHSetFInfoAsync(&hfs));
	FSSpec spec;
	hfs.ioParam.ioMisc = (Ptr) &spec;
	COMPARE(hfs, hfs.ioParam.ioResult, PBMakeFSSpecSync(&hfs), PBMakeFSSpecAsync(&hfs));
	hfs.ioParam.ioMisc = NULL;
	COMPARE(hfs, hfs.ioParam.ioResult, PBHGetLogInInfoSync(&hfs), PBHGetLogInInfoAsync(&hfs));
	COMPARE(hfs, hfs.ioParam.ioResult, PBHMoveRenameSync(&hfs), PBHMoveRenameAsync(&hfs));
	COMPARE(hfs, hfs.ioParam.ioResult, PBExchangeFilesSync(&hfs), PBExchangeFilesAsync(&hfs));
	COMPARE(hfs, hfs.ioParam.ioResult, PBGetForeignPrivsSync(&hfs), PBGetForeignPrivsAsync(&hfs));
	COMPARE(hfs, hfs.ioParam.ioResult, PBSetForeignPrivsSync(&hfs), PBSetForeignPrivsAsync(&hfs));
	COMPARE(hfs, hfs.ioParam.ioResult, PBShareSync(&hfs), PBShareAsync(&hfs));
	COMPARE(hfs, hfs.ioParam.ioResult, PBUnshareSync(&hfs), PBUnshareAsync(&hfs));
	COMPARE(hfs, hfs.ioParam.ioResult, PBGetUGEntrySync(&hfs), PBGetUGEntryAsync(&hfs));

	XVolumeParam volume = {0};
	volume.ioVRefNum = -32767;
	volume.ioCompletion = upp;
	COMPARE(volume, volume.ioResult, PBXGetVolInfoSync(&volume), PBXGetVolInfoAsync(&volume));
	WDPBRec working = {0};
	working.ioVRefNum = -32767;
	working.ioNamePtr = name;
	working.ioCompletion = upp;
	COMPARE(working, working.ioResult, PBHSetVolSync(&working), PBHSetVolAsync(&working));
	COMPARE(working, working.ioResult, PBHGetVolSync(&working), PBHGetVolAsync(&working));
	CMovePBRec move = {0};
	move.ioVRefNum = -32767;
	move.ioNamePtr = name;
	move.ioNewName = name;
	move.ioCompletion = upp;
	COMPARE(move, move.ioResult, PBCatMoveSync(&move), PBCatMoveAsync(&move));

	DTPBRec desktop = {0};
	desktop.ioDTRefNum = -1;
	desktop.ioNamePtr = name;
	desktop.ioCompletion = upp;
	COMPARE(desktop, desktop.ioResult, PBDTAddIconSync(&desktop), PBDTAddIconAsync(&desktop));
	COMPARE(desktop, desktop.ioResult, PBDTGetIconSync(&desktop), PBDTGetIconAsync(&desktop));
	COMPARE(desktop, desktop.ioResult, PBDTGetIconInfoSync(&desktop), PBDTGetIconInfoAsync(&desktop));
	COMPARE(desktop, desktop.ioResult, PBDTAddAPPLSync(&desktop), PBDTAddAPPLAsync(&desktop));
	COMPARE(desktop, desktop.ioResult, PBDTRemoveAPPLSync(&desktop), PBDTRemoveAPPLAsync(&desktop));
	COMPARE(desktop, desktop.ioResult, PBDTGetAPPLSync(&desktop), PBDTGetAPPLAsync(&desktop));
	COMPARE(desktop, desktop.ioResult, PBDTSetCommentSync(&desktop), PBDTSetCommentAsync(&desktop));
	COMPARE(desktop, desktop.ioResult, PBDTRemoveCommentSync(&desktop), PBDTRemoveCommentAsync(&desktop));
	COMPARE(desktop, desktop.ioResult, PBDTGetCommentSync(&desktop), PBDTGetCommentAsync(&desktop));
	COMPARE(desktop, desktop.ioResult, PBDTFlushSync(&desktop), PBDTFlushAsync(&desktop));
	COMPARE(desktop, desktop.ioResult, PBDTResetSync(&desktop), PBDTResetAsync(&desktop));
	COMPARE(desktop, desktop.ioResult, PBDTGetInfoSync(&desktop), PBDTGetInfoAsync(&desktop));
	COMPARE(desktop, desktop.ioResult, PBDTDeleteSync(&desktop), PBDTDeleteAsync(&desktop));

	nested.ref = &root;
	nested.parentRef = &root;
	FSRefParam outer = nested;
	outer.ioCompletion = NewIOCompletionUPP(finishedAndWaits);
	unsigned prior = __atomic_load_n(&completions, __ATOMIC_ACQUIRE);
	PBCompareFSRefsAsync(&outer);
	// Mac OS X 10.14 does not pass this: it no longer offers the wait
	CHECK(completed(prior + 1) && waited == noErr);

	// The size that callers built with 2-byte alignment give the block
	CHECK(sizeof(ParamBlockRec) == 80);

	DisposeIOCompletionUPP(upp);
	return 0;
}
