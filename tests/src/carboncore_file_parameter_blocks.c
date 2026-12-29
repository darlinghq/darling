// Copyright (C) 2026 Lubos Dolezel

#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d: %s\n", __LINE__, #test); return 1; } } while (0)

static int completions;
static ParmBlkPtr completedBlock;

static void completed(ParmBlkPtr block)
{
	completedBlock = block;
	__sync_add_and_fetch(&completions, 1);
}

static Boolean completedOnce(const void* block)
{
	for (int i = 0; i < 2000 && !__sync_fetch_and_add(&completions, 0); ++i)
		usleep(1000);
	Boolean result = __sync_fetch_and_add(&completions, 0) == 1 && completedBlock == block;
	__sync_lock_test_and_set(&completions, 0);
	return result;
}

static void notify(FNMessage message, OptionBits flags, void* refcon, FNSubscriptionRef subscription)
{
	if (message == kFNDirectoryModifiedMessage && flags == 2 && !subscription)
		++*(unsigned*) refcon;
}

#define CHECK_ASYNC(call, block, header) do { \
	__typeof__(block) original = (block); \
	OSStatus syncResult = call##Sync(&(block)); \
	(block) = original; \
	(block).header.ioCompletion = completion; \
	(void) call##Async(&(block)); \
	CHECK(completedOnce(&(block))); \
	CHECK((block).header.ioResult == syncResult); \
} while (0)

#define CHECK_BLOCK(call, block) do { \
	__typeof__(block) original = (block); \
	OSStatus syncResult = call##Sync(&(block)); \
	(block) = original; \
	(block).ioCompletion = completion; \
	(void) call##Async(&(block)); \
	CHECK(completedOnce(&(block))); \
	CHECK((block).ioResult == syncResult); \
} while (0)

int main(void)
{
	char path[] = "/tmp/carbon-pb.XXXXXX";
	CHECK(mkdtemp(path));
	FSRef directory, file, other;
	CHECK(FSPathMakeRef((const UInt8*) path, &directory, NULL) == noErr);
	CHECK(FSIsFSRefValid(&directory));

	FSRefParam pb = {0};
	pb.ref = &directory;
	pb.newRef = &directory;
	pb.parentRef = &directory;
	IOCompletionUPP completion = NewIOCompletionUPP(completed);
	CHECK(completion);
	InvokeIOCompletionUPP((ParmBlkPtr) &pb, completion);
	CHECK(completedOnce(&pb));
	CHECK(PBCompareFSRefsSync(&pb) == noErr);
	CHECK_BLOCK(PBCompareFSRefs, pb);

	const UniChar leaf[] = {'f'};
	pb.name = leaf;
	pb.nameLength = 1;
	pb.newRef = &file;
	PBCreateFileUnicodeAsync(&pb);
	CHECK(completedOnce(&pb) && pb.ioResult == noErr && FSIsFSRefValid(&file));
	PBMakeFSRefUnicodeAsync(&pb);
	CHECK(completedOnce(&pb) && pb.ioResult == noErr);
	pb.ref = &file;
	CHECK_BLOCK(PBGetCatalogInfo, pb);
	CHECK_BLOCK(PBSetCatalogInfo, pb);

	const UniChar subdir[] = {'s'};
	pb.ref = &directory;
	pb.newRef = &other;
	pb.name = subdir;
	PBCreateDirectoryUnicodeAsync(&pb);
	CHECK(completedOnce(&pb) && pb.ioResult == noErr);
	pb.ref = &file;
	pb.parentRef = &other;
	pb.newRef = &file;
	PBMoveObjectAsync(&pb);
	CHECK(completedOnce(&pb) && pb.ioResult == noErr);
	pb.name = (const UniChar[]){'g'};
	PBRenameUnicodeAsync(&pb);
	CHECK(completedOnce(&pb) && pb.ioResult == noErr);
	pb.parentRef = NULL;
	CHECK_BLOCK(PBExchangeObjects, pb);

	HFSUniStr255 fork;
	CHECK(FSGetResourceForkName(&fork) == noErr);
	FSForkIOParam forkPB = {0};
	forkPB.ref = &file;
	forkPB.forkNameLength = fork.length;
	forkPB.forkName = fork.unicode;
	forkPB.ioCompletion = completion;
	PBCreateForkAsync(&forkPB);
	CHECK(completedOnce(&forkPB) && forkPB.ioResult == noErr);
	PBDeleteForkAsync(&forkPB);
	CHECK(completedOnce(&forkPB) && forkPB.ioResult == noErr);
	CHECK(PBCreateForkSync(&forkPB) == noErr);
	CHECK(PBDeleteForkSync(&forkPB) == noErr);

	PBDeleteObjectAsync(&pb);
	CHECK(completedOnce(&pb) && pb.ioResult == noErr && !FSIsFSRefValid(&file));
	CHECK(FSDeleteObject(&other) == noErr);

	FSIORefNum refNum;
	const UniChar created[] = {'c'};
	CHECK(FSCreateFileAndOpenForkUnicode(&directory, 1, created, 0, NULL, 0, NULL, fsRdWrPerm, &refNum, &file) == noErr);
	CHECK(FSCloseFork(refNum) == noErr && FSDeleteObject(&file) == noErr);

	FSRefParam missing = {0};
	missing.ioNamePtr = (ConstStringPtr) "\010not-here";
	missing.newRef = &file;
	CHECK_BLOCK(PBMakeFSRef, missing);

	// Compare the result of the two entry points on parameter blocks for unavailable files or volumes.
	HParamBlockRec h = {0};
	Str255 absent;
	absent[0] = (UInt8) snprintf((char*) absent + 1, sizeof(absent) - 1, "%s/s/f", path);
	h.ioParam.ioNamePtr = absent;
	h.ioParam.ioRefNum = -1;
	h.ioParam.ioVRefNum = -32767;
	CHECK_ASYNC(PBHGetVolParms, h, ioParam);
	CHECK_ASYNC(PBHOpenDeny, h, ioParam);
	CHECK_ASYNC(PBHOpenRFDeny, h, ioParam);
	CHECK_ASYNC(PBHGetDirAccess, h, ioParam);
	CHECK_ASYNC(PBHSetDirAccess, h, ioParam);
	CHECK_ASYNC(PBHMapID, h, ioParam);
	CHECK_ASYNC(PBHMapName, h, ioParam);
	CHECK_ASYNC(PBHCopyFile, h, ioParam);
	CHECK_ASYNC(PBCreateFileIDRef, h, ioParam);
	CHECK_ASYNC(PBResolveFileIDRef, h, ioParam);
	CHECK_ASYNC(PBDeleteFileIDRef, h, ioParam);
	CHECK_ASYNC(PBDirCreate, h, ioParam);
	CHECK_ASYNC(PBHGetVInfo, h, ioParam);
	CHECK_ASYNC(PBHOpen, h, ioParam);
	CHECK_ASYNC(PBHOpenRF, h, ioParam);
	CHECK_ASYNC(PBHOpenDF, h, ioParam);
	CHECK_ASYNC(PBHCreate, h, ioParam);
	CHECK_ASYNC(PBHDelete, h, ioParam);
	CHECK_ASYNC(PBHRename, h, ioParam);
	CHECK_ASYNC(PBHRstFLock, h, ioParam);
	CHECK_ASYNC(PBHSetFLock, h, ioParam);
	CHECK_ASYNC(PBHGetFInfo, h, ioParam);
	CHECK_ASYNC(PBHSetFInfo, h, ioParam);
	CHECK_ASYNC(PBMakeFSSpec, h, ioParam);
	CHECK_ASYNC(PBHGetLogInInfo, h, ioParam);
	CHECK_ASYNC(PBHMoveRename, h, ioParam);
	CHECK_ASYNC(PBExchangeFiles, h, ioParam);
	CHECK_ASYNC(PBGetForeignPrivs, h, ioParam);
	CHECK_ASYNC(PBSetForeignPrivs, h, ioParam);
	CHECK_ASYNC(PBShare, h, ioParam);
	CHECK_ASYNC(PBUnshare, h, ioParam);
	CHECK_ASYNC(PBGetUGEntry, h, ioParam);

	ParamBlockRec io = {0};
	io.ioParam.ioVRefNum = -32767;
	io.ioParam.ioRefNum = -1;
	CHECK_ASYNC(PBFlushVol, io, ioParam);
	CHECK_ASYNC(PBAllocate, io, ioParam);
	CHECK_ASYNC(PBLockRange, io, ioParam);
	CHECK_ASYNC(PBUnlockRange, io, ioParam);
	CHECK_ASYNC(PBAllocContig, io, ioParam);

	XVolumeParam vol = {0};
	vol.ioVRefNum = -32767;
	CHECK_BLOCK(PBXGetVolInfo, vol);
	WDPBRec wd = {0};
	wd.ioVRefNum = -32767;
	CHECK_BLOCK(PBHSetVol, wd);
	CHECK_BLOCK(PBHGetVol, wd);
	CMovePBRec move = {0};
	move.ioVRefNum = -32767;
	move.ioNamePtr = (StringPtr) "\010not-here";
	CHECK_BLOCK(PBCatMove, move);

	DTPBRec desktop = {0};
	desktop.ioDTRefNum = -1;
	CHECK_BLOCK(PBDTAddIcon, desktop);
	CHECK_BLOCK(PBDTGetIcon, desktop);
	CHECK_BLOCK(PBDTGetIconInfo, desktop);
	CHECK_BLOCK(PBDTAddAPPL, desktop);
	CHECK_BLOCK(PBDTRemoveAPPL, desktop);
	CHECK_BLOCK(PBDTGetAPPL, desktop);
	CHECK_BLOCK(PBDTSetComment, desktop);
	CHECK_BLOCK(PBDTRemoveComment, desktop);
	CHECK_BLOCK(PBDTGetComment, desktop);
	CHECK_BLOCK(PBDTFlush, desktop);
	CHECK_BLOCK(PBDTReset, desktop);
	CHECK_BLOCK(PBDTGetInfo, desktop);
	CHECK_BLOCK(PBDTDelete, desktop);

	unsigned notifications = 0;
	FNSubscriptionUPP notification = NewFNSubscriptionUPP(notify);
	InvokeFNSubscriptionUPP(kFNDirectoryModifiedMessage, 2, &notifications, NULL, notification);
	DisposeFNSubscriptionUPP(notification);
	CHECK(notifications == 1);
	DisposeIOCompletionUPP(completion);

	FSVolumeRefNum volume;
	CFURLRef url = NULL;
	CHECK(FSGetVolumeInfo(0, 1, &volume, 0, NULL, NULL, NULL) == noErr);
	CHECK(FSCopyURLForVolume(volume, &url) == noErr && url);
	CFRelease(url);
	CHECK(rmdir(path) == 0);
	return 0;
}
