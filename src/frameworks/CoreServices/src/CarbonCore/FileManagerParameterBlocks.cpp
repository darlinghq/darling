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

#include <CarbonCore/Files.h>
#include <CarbonCore/Devices.h>
#include <CarbonCore/DriverServices.h>
#include "FileManagerWork.h"
#include <chrono>
#include <cstring>
#include <unistd.h>
#include <CarbonCore/MacErrors.h>
#include <CarbonCore/MixedModeCallable.h>

template<class Block, class Callback, class Function>
static OSErr queueParameterBlock(Block* block, volatile OSErr& result, Callback completion, Function work, size_t size = sizeof(Block))
{
	const auto offset = reinterpret_cast<const char*>(const_cast<const OSErr*>(&result))
		- reinterpret_cast<const char*>(block);
	const auto following = offset + sizeof(result);
	__atomic_store_n(&result, 1, __ATOMIC_RELEASE);
	auto finish = [block, &result, completion](OSErr error) {
		__atomic_store_n(&result, error, __ATOMIC_RELEASE);
		if (completion)
			_MixedModeCallableProc(reinterpret_cast<void (*)(Block*)>(completion))(block);
	};
	OSErr submitted = enqueueFileManagerWork([block, work, finish, size, offset, following] {
		// The synchronous routine sets ioResult. Keep it private until all output fields are ready.
		// A legacy union can name a single member allocated by the caller, so copy only that member.
		Block local = {};
		char* original = reinterpret_cast<char*>(block);
		char* copy = reinterpret_cast<char*>(&local);
		memcpy(copy, original, offset);
		memcpy(copy + following, original + following, size - following);
		OSErr status;
		try
		{
			status = (OSErr) work(&local);
		}
		catch (const std::bad_alloc&)
		{
			status = memFullErr;
		}
		memcpy(original, copy, offset);
		memcpy(original + following, copy + following, size - following);
		finish(status);
	});
	if (submitted != noErr)
		finish(submitted);
	return submitted;
}

#if !__LP64__
IOCompletionUPP NewIOCompletionUPP(IOCompletionProcPtr userRoutine)
{
	return reinterpret_cast<IOCompletionUPP>(userRoutine);
}

void DisposeIOCompletionUPP(IOCompletionUPP userUPP) { (void) userUPP; }

void InvokeIOCompletionUPP(ParmBlkPtr paramBlock, IOCompletionUPP userUPP)
{
	_MixedModeCallableProc(reinterpret_cast<IOCompletionProcPtr>(userUPP))(paramBlock);
}

OSErr PBMakeFSSpecSync(HParmBlkPtr paramBlock)
{
	if (!paramBlock)
		return paramErr;
	return paramBlock->ioParam.ioResult = FSMakeFSSpec(paramBlock->ioParam.ioVRefNum,
		paramBlock->fileParam.ioDirID, paramBlock->ioParam.ioNamePtr,
		reinterpret_cast<FSSpec*>(paramBlock->ioParam.ioMisc));
}

// A completion routine can release or resubmit the parameter block.
#define HFS_ASYNC(name, type, resultField, completionField, blockSize) \
	OSErr name##Async(type paramBlock) \
	{ \
		if (!paramBlock) \
			return paramErr; \
		return queueParameterBlock(paramBlock, paramBlock->resultField, paramBlock->completionField, name##Sync, blockSize); \
	}
HFS_ASYNC(PBHGetVolParms, HParmBlkPtr, ioParam.ioResult, ioParam.ioCompletion, sizeof(paramBlock->ioParam))
HFS_ASYNC(PBFlushVol, ParmBlkPtr, ioParam.ioResult, ioParam.ioCompletion, sizeof(paramBlock->ioParam))
HFS_ASYNC(PBHOpenDeny, HParmBlkPtr, ioParam.ioResult, ioParam.ioCompletion, sizeof(paramBlock->accessParam))
HFS_ASYNC(PBHOpenRFDeny, HParmBlkPtr, ioParam.ioResult, ioParam.ioCompletion, sizeof(paramBlock->accessParam))
HFS_ASYNC(PBHGetDirAccess, HParmBlkPtr, ioParam.ioResult, ioParam.ioCompletion, sizeof(paramBlock->accessParam))
HFS_ASYNC(PBHSetDirAccess, HParmBlkPtr, ioParam.ioResult, ioParam.ioCompletion, sizeof(paramBlock->accessParam))
HFS_ASYNC(PBHMapID, HParmBlkPtr, ioParam.ioResult, ioParam.ioCompletion, sizeof(paramBlock->objParam))
HFS_ASYNC(PBHMapName, HParmBlkPtr, ioParam.ioResult, ioParam.ioCompletion, sizeof(paramBlock->objParam))
HFS_ASYNC(PBHCopyFile, HParmBlkPtr, ioParam.ioResult, ioParam.ioCompletion, sizeof(paramBlock->copyParam))
HFS_ASYNC(PBCreateFileIDRef, HParmBlkPtr, ioParam.ioResult, ioParam.ioCompletion, sizeof(paramBlock->fidParam))
HFS_ASYNC(PBResolveFileIDRef, HParmBlkPtr, ioParam.ioResult, ioParam.ioCompletion, sizeof(paramBlock->fidParam))
HFS_ASYNC(PBDeleteFileIDRef, HParmBlkPtr, ioParam.ioResult, ioParam.ioCompletion, sizeof(paramBlock->fidParam))
HFS_ASYNC(PBXGetVolInfo, XVolumeParamPtr, ioResult, ioCompletion, sizeof(*paramBlock))
HFS_ASYNC(PBAllocate, ParmBlkPtr, ioParam.ioResult, ioParam.ioCompletion, sizeof(paramBlock->ioParam))
HFS_ASYNC(PBLockRange, ParmBlkPtr, ioParam.ioResult, ioParam.ioCompletion, sizeof(paramBlock->ioParam))
HFS_ASYNC(PBUnlockRange, ParmBlkPtr, ioParam.ioResult, ioParam.ioCompletion, sizeof(paramBlock->ioParam))
HFS_ASYNC(PBHSetVol, WDPBPtr, ioResult, ioCompletion, sizeof(*paramBlock))
HFS_ASYNC(PBHGetVol, WDPBPtr, ioResult, ioCompletion, sizeof(*paramBlock))
HFS_ASYNC(PBCatMove, CMovePBPtr, ioResult, ioCompletion, sizeof(*paramBlock))
HFS_ASYNC(PBDirCreate, HParmBlkPtr, ioParam.ioResult, ioParam.ioCompletion, sizeof(paramBlock->fileParam))
HFS_ASYNC(PBAllocContig, ParmBlkPtr, ioParam.ioResult, ioParam.ioCompletion, sizeof(paramBlock->ioParam))
HFS_ASYNC(PBHGetVInfo, HParmBlkPtr, ioParam.ioResult, ioParam.ioCompletion, sizeof(paramBlock->volumeParam))
HFS_ASYNC(PBHOpen, HParmBlkPtr, ioParam.ioResult, ioParam.ioCompletion, sizeof(paramBlock->fileParam))
HFS_ASYNC(PBHOpenRF, HParmBlkPtr, ioParam.ioResult, ioParam.ioCompletion, sizeof(paramBlock->fileParam))
HFS_ASYNC(PBHOpenDF, HParmBlkPtr, ioParam.ioResult, ioParam.ioCompletion, sizeof(paramBlock->fileParam))
HFS_ASYNC(PBHCreate, HParmBlkPtr, ioParam.ioResult, ioParam.ioCompletion, sizeof(paramBlock->fileParam))
HFS_ASYNC(PBHDelete, HParmBlkPtr, ioParam.ioResult, ioParam.ioCompletion, sizeof(paramBlock->fileParam))
HFS_ASYNC(PBHRename, HParmBlkPtr, ioParam.ioResult, ioParam.ioCompletion, sizeof(paramBlock->fileParam))
HFS_ASYNC(PBHRstFLock, HParmBlkPtr, ioParam.ioResult, ioParam.ioCompletion, sizeof(paramBlock->fileParam))
HFS_ASYNC(PBHSetFLock, HParmBlkPtr, ioParam.ioResult, ioParam.ioCompletion, sizeof(paramBlock->fileParam))
HFS_ASYNC(PBHGetFInfo, HParmBlkPtr, ioParam.ioResult, ioParam.ioCompletion, sizeof(paramBlock->fileParam))
HFS_ASYNC(PBHSetFInfo, HParmBlkPtr, ioParam.ioResult, ioParam.ioCompletion, sizeof(paramBlock->fileParam))
HFS_ASYNC(PBMakeFSSpec, HParmBlkPtr, ioParam.ioResult, ioParam.ioCompletion, sizeof(paramBlock->fileParam))
HFS_ASYNC(PBHGetLogInInfo, HParmBlkPtr, ioParam.ioResult, ioParam.ioCompletion, sizeof(paramBlock->ioParam))
HFS_ASYNC(PBHMoveRename, HParmBlkPtr, ioParam.ioResult, ioParam.ioCompletion, sizeof(paramBlock->copyParam))
HFS_ASYNC(PBExchangeFiles, HParmBlkPtr, ioParam.ioResult, ioParam.ioCompletion, sizeof(paramBlock->fidParam))
HFS_ASYNC(PBGetForeignPrivs, HParmBlkPtr, ioParam.ioResult, ioParam.ioCompletion, sizeof(paramBlock->foreignPrivParam))
HFS_ASYNC(PBSetForeignPrivs, HParmBlkPtr, ioParam.ioResult, ioParam.ioCompletion, sizeof(paramBlock->foreignPrivParam))
HFS_ASYNC(PBDTAddIcon, DTPBPtr, ioResult, ioCompletion, sizeof(*paramBlock))
HFS_ASYNC(PBDTGetIcon, DTPBPtr, ioResult, ioCompletion, sizeof(*paramBlock))
HFS_ASYNC(PBDTGetIconInfo, DTPBPtr, ioResult, ioCompletion, sizeof(*paramBlock))
HFS_ASYNC(PBDTAddAPPL, DTPBPtr, ioResult, ioCompletion, sizeof(*paramBlock))
HFS_ASYNC(PBDTRemoveAPPL, DTPBPtr, ioResult, ioCompletion, sizeof(*paramBlock))
HFS_ASYNC(PBDTGetAPPL, DTPBPtr, ioResult, ioCompletion, sizeof(*paramBlock))
HFS_ASYNC(PBDTSetComment, DTPBPtr, ioResult, ioCompletion, sizeof(*paramBlock))
HFS_ASYNC(PBDTRemoveComment, DTPBPtr, ioResult, ioCompletion, sizeof(*paramBlock))
HFS_ASYNC(PBDTGetComment, DTPBPtr, ioResult, ioCompletion, sizeof(*paramBlock))
HFS_ASYNC(PBDTFlush, DTPBPtr, ioResult, ioCompletion, sizeof(*paramBlock))
HFS_ASYNC(PBDTReset, DTPBPtr, ioResult, ioCompletion, sizeof(*paramBlock))
HFS_ASYNC(PBDTGetInfo, DTPBPtr, ioResult, ioCompletion, sizeof(*paramBlock))
HFS_ASYNC(PBDTDelete, DTPBPtr, ioResult, ioCompletion, sizeof(*paramBlock))
HFS_ASYNC(PBShare, HParmBlkPtr, ioParam.ioResult, ioParam.ioCompletion, sizeof(paramBlock->ioParam))
HFS_ASYNC(PBUnshare, HParmBlkPtr, ioParam.ioResult, ioParam.ioCompletion, sizeof(paramBlock->ioParam))
HFS_ASYNC(PBGetUGEntry, HParmBlkPtr, ioParam.ioResult, ioParam.ioCompletion, sizeof(paramBlock->ioParam))
HFS_ASYNC(PBSetVInfo, HParmBlkPtr, ioParam.ioResult, ioParam.ioCompletion, sizeof(paramBlock->volumeParam))
HFS_ASYNC(PBGetXCatInfo, XCInfoPBPtr, ioResult, ioCompletion, sizeof(*paramBlock))
#undef HFS_ASYNC
#endif

OSErr PBCompareFSRefsSync(FSRefParam* paramBlock)
{
	if (!paramBlock)
		return paramErr;
	// QUIRK: the second item is in parentRef, not in newRef. Observed on Mac OS X 10.14.4 (i386, tier 2).
	// Test: carboncore_file_parameter_blocks.
	return paramBlock->ioResult = FSCompareFSRefs(paramBlock->ref, paramBlock->parentRef);
}

OSErr PBCreateForkSync(FSForkIOParam* paramBlock)
{
	if (!paramBlock)
		return paramErr;
	return paramBlock->ioResult = FSCreateFork(paramBlock->ref, paramBlock->forkNameLength, paramBlock->forkName);
}

OSErr PBDeleteForkSync(FSForkIOParam* paramBlock)
{
	if (!paramBlock)
		return paramErr;
	return paramBlock->ioResult = FSDeleteFork(paramBlock->ref, paramBlock->forkNameLength, paramBlock->forkName);
}

#define FS_ASYNC(name, type) \
	void name##Async(type* paramBlock) \
	{ \
		if (paramBlock) \
			queueParameterBlock(paramBlock, paramBlock->ioResult, paramBlock->ioCompletion, name##Sync); \
	}

#if !__LP64__
FS_ASYNC(PBMakeFSRef, FSRefParam)
FS_ASYNC(PBCreateFileAndOpenForkUnicode, FSRefForkIOParam)
FS_ASYNC(PBGetForkCBInfo, FSForkCBInfoParam)
FS_ASYNC(PBGetVolumeInfo, FSVolumeInfoParam)
FS_ASYNC(PBSetVolumeInfo, FSVolumeInfoParam)
#endif
FS_ASYNC(PBMakeFSRefUnicode, FSRefParam)
FS_ASYNC(PBCompareFSRefs, FSRefParam)
FS_ASYNC(PBCreateFileUnicode, FSRefParam)
FS_ASYNC(PBCreateDirectoryUnicode, FSRefParam)
FS_ASYNC(PBDeleteObject, FSRefParam)
FS_ASYNC(PBMoveObject, FSRefParam)
FS_ASYNC(PBExchangeObjects, FSRefParam)
FS_ASYNC(PBRenameUnicode, FSRefParam)
FS_ASYNC(PBGetCatalogInfo, FSRefParam)
FS_ASYNC(PBSetCatalogInfo, FSRefParam)
FS_ASYNC(PBCreateFork, FSForkIOParam)
FS_ASYNC(PBDeleteFork, FSForkIOParam)
#undef FS_ASYNC

Boolean FSIsFSRefValid(const FSRef* ref)
{
	return ref && FSCompareFSRefs(ref, ref) == noErr;
}

#if !__LP64__
OSStatus FSCreateFileAndOpenForkUnicode(const FSRef* parentRef, UniCharCount nameLength, const UniChar* name,
	FSCatalogInfoBitmap whichInfo, const FSCatalogInfo* catalogInfo, UniCharCount forkNameLength,
	const UniChar* forkName, SInt8 permissions, SInt16* forkRefNum, FSRef* newRef)
{
	if (!forkRefNum || (forkNameLength && !forkName))
		return paramErr;

	FSRef ref;
	OSStatus result = FSCreateFileUnicode(parentRef, nameLength, name, whichInfo, catalogInfo, &ref, nullptr);
	if (result != noErr)
		return result;

	result = FSOpenFork(&ref, forkNameLength, forkName, permissions, forkRefNum);
	if (result != noErr)
	{
		FSDeleteObject(&ref);
		return result;
	}
	if (newRef)
		*newRef = ref;
	return noErr;
}
#endif

#if !__LP64__
OSStatus PBCreateFileAndOpenForkUnicodeSync(FSRefForkIOParamPtr pb)
{
	if (!pb)
		return paramErr;
	return pb->ioResult = FSCreateFileAndOpenForkUnicode(pb->parentRef, pb->nameLength, pb->name, pb->whichInfo,
		pb->catInfo, pb->forkNameLength, pb->forkName, pb->permissions, &pb->forkRefNum, pb->newRef);
}

OSErr PBGetForkCBInfoSync(FSForkCBInfoParam* pb)
{
	if (!pb)
		return paramErr;
	return pb->ioResult = FSGetForkCBInfo(pb->desiredRefNum, pb->volumeRefNum, &pb->iterator, &pb->actualRefNum,
		pb->forkInfo, pb->ref, pb->forkName);
}

OSStatus PBXLockRangeSync(FSRangeLockParamPtr pb)
{
	if (!pb)
		return paramErr;
	return pb->ioResult = FSLockRange(pb->forkRefNum, pb->positionMode, pb->positionOffset, pb->requestCount, &pb->rangeStart);
}

OSStatus PBXUnlockRangeSync(FSRangeLockParamPtr pb)
{
	if (!pb)
		return paramErr;
	return pb->ioResult = FSUnlockRange(pb->forkRefNum, pb->positionMode, pb->positionOffset, pb->requestCount, &pb->rangeStart);
}

OSStatus PBXLockRangeAsync(FSRangeLockParamPtr pb)
{
	return pb ? (OSStatus) queueParameterBlock(pb, pb->ioResult, pb->ioCompletion, PBXLockRangeSync) : (OSStatus) paramErr;
}

OSStatus PBXUnlockRangeAsync(FSRangeLockParamPtr pb)
{
	return pb ? (OSStatus) queueParameterBlock(pb, pb->ioResult, pb->ioCompletion, PBXUnlockRangeSync) : (OSStatus) paramErr;
}

OSErr PBGetVolumeInfoSync(FSVolumeInfoParam* pb)
{
	if (!pb)
		return paramErr;
	return pb->ioResult = FSGetVolumeInfo(pb->ioVRefNum, pb->volumeIndex, &pb->ioVRefNum, pb->whichInfo,
		pb->volumeInfo, pb->volumeName, pb->ref);
}

OSErr PBSetVolumeInfoSync(FSVolumeInfoParam* pb)
{
	if (!pb)
		return paramErr;
	return pb->ioResult = FSSetVolumeInfo(pb->ioVRefNum, pb->whichInfo, pb->volumeInfo);
}

OSErr PBSetVInfoSync(HParmBlkPtr pb)
{
	if (!pb)
		return paramErr;
	HVolumeParam& volume = pb->volumeParam;
	FSVolumeInfo info = {};
	info.backupDate.lowSeconds = volume.ioVBkUp;
	// the bytes as PBHGetVInfo returns them
	memcpy(info.finderInfo, volume.ioVFndrInfo, sizeof(info.finderInfo));
	return volume.ioResult = FSSetVolumeInfo(volume.ioVRefNum, kFSVolInfoBackupDate | kFSVolInfoFinderInfo, &info);
}

// Mac OS X 10.14.4 only returns paramErr for any block (measured, i386); this follows the documentation of the Mac OS X 10.4
// era, when programs could use the call.
OSErr PBGetXCatInfoSync(XCInfoPBPtr pb)
{
	if (!pb)
		return paramErr;
	CInfoPBRec info = {};
	info.hFileInfo.ioNamePtr = pb->ioNamePtr;
	info.hFileInfo.ioVRefNum = pb->ioVRefNum;
	info.hFileInfo.ioDirID = pb->ioDirID;
	OSErr result = PBGetCatInfoSync(&info);
	if (result != noErr)
		return pb->ioResult = result;

	// Local files use the ordinary catalog name as their short name.
	if (pb->ioShortNamePtr && pb->ioNamePtr)
	{
		// ioNamePtr may be a long partial path; a short name holds at most 31 characters
		const UInt8 length = pb->ioNamePtr[0] < 31 ? pb->ioNamePtr[0] : 31;
		memmove(pb->ioShortNamePtr + 1, pb->ioNamePtr + 1, length);
		pb->ioShortNamePtr[0] = length;
	}
	pb->ioPDType = 0;
	pb->ioPDAuxType = 0;
	// a folder (attribute bit 4) has its window rectangle where a file has its type
	UInt32 type = (info.hFileInfo.ioFlAttrib & 0x10) ? 0 : info.hFileInfo.ioFlFndrInfo.fdType;
	if ((type >> 24) == 'p')
	{
		pb->ioPDType = (type >> 16) & 0xff;
		pb->ioPDAuxType = type & 0xffff;
	}
	return pb->ioResult = noErr;
}

// Mac OS X 10.14.4 only returns paramErr for any block (measured, i386); this follows the documentation of the Mac OS X 10.4
// era, when programs could use the call.
OSErr PBWaitIOComplete(ParmBlkPtr paramBlock, Duration timeout)
{
	if (!paramBlock)
		return paramErr;

	// Durations below zero are microseconds, and positive durations are milliseconds.
	using namespace std::chrono;
	auto duration = timeout < 0 ? microseconds(-(int64_t) timeout) : milliseconds(timeout);
	auto deadline = steady_clock::now() + duration;
	for (;;)
	{
		OSErr result = __atomic_load_n(&paramBlock->ioParam.ioResult, __ATOMIC_ACQUIRE);
		if (result <= 0)
			return result;
		// A timeout leaves the request running and returns ioInProgress.
		if (timeout != durationForever && steady_clock::now() >= deadline)
			return result;
		if (!runFileManagerWorkOnWorker())
			usleep(1000);
	}
}
#endif
