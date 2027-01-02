/*
This file is part of Darling.

Copyright (C) 2020 Lubos Dolezel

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


#ifndef _CS_FILES_H
#define _CS_FILES_H
#include <CoreServices/MacTypes.h>
#include <CoreServices/FileManager.h>
#include <CoreFoundation/CFUUID.h>
#include <CoreFoundation/CFRunLoop.h>
#include <CoreFoundation/CFDictionary.h>
#include <sys/types.h>
#include <sys/acl.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
	fsCurPerm = 0,
	fsRdPerm = 1,
	fsWrPerm = 2,
	fsRdWrPerm = 3,
	fsRdWrShPerm = 4,
	dsRdWrShPerm = 4,
};

typedef SInt16 FSVolumeRefNum;
typedef UInt32 FSVolumeInfoBitmap;

enum {
	kFSInvalidVolumeRefNum = 0
};

enum {
	fsRtParID = 1,
	fsRtDirID = 2
};

// Positioning modes of the fork I/O calls (ioPosMode / positionMode).
enum {
	fsAtMark = 0,
	fsFromStart = 1,
	fsFromLEOF = 2,
	fsFromMark = 3
};

// Flags that can be or-ed into a positioning mode.
enum {
	kFSAllowConcurrentAsyncIOBit = 3,
	kFSAllowConcurrentAsyncIOMask = 0x0008,
	kFSPleaseCacheBit = 4,
	kFSPleaseCacheMask = 0x0010,
	kFSNoCacheBit = 5,
	kFSNoCacheMask = 0x0020,
	kFSForceReadBit = 6,
	kFSForceReadMask = 0x0040,
	kFSNewLineBit = 7,
	kFSNewLineMask = 0x0080,
	kFSNewLineCharMask = 0xFF00
};

typedef struct OpaqueFSIterator* FSIterator;

enum {
	kFSIterateFlat = 0,
	kFSIterateSubtree = 1,
	kFSIterateDelete = 2,
	kFSIterateReserved = (int) 0xFFFFFFFC
};
typedef OptionBits FSIteratorFlags;

// What a catalog search compares (the search bits of a CSParam and of FSSearchParams). Several share a value: the
// directory names are those of the file ones for the fields both have.
enum {
	fsSBPartialName = 0x00000001,
	fsSBFullName = 0x00000002,
	fsSBFlAttrib = 0x00000004,
	fsSBFlFndrInfo = 0x00000008,
	fsSBFlLgLen = 0x00000020,
	fsSBFlPyLen = 0x00000040,
	fsSBFlRLgLen = 0x00000080,
	fsSBFlRPyLen = 0x00000100,
	fsSBFlCrDat = 0x00000200,
	fsSBFlMdDat = 0x00000400,
	fsSBFlBkDat = 0x00000800,
	fsSBFlXFndrInfo = 0x00001000,
	fsSBFlParID = 0x00002000,
	fsSBNegate = 0x00004000,
	fsSBDrUsrWds = 0x00000008,
	fsSBDrNmFls = 0x00000010,
	fsSBDrCrDat = 0x00000200,
	fsSBDrMdDat = 0x00000400,
	fsSBDrBkDat = 0x00000800,
	fsSBDrFndrInfo = 0x00001000,
	fsSBDrParID = 0x00002000,
	fsSBNodeID = 0x00008000,
	fsSBAttributeModDate = 0x00010000,
	fsSBAccessDate = 0x00020000,
	fsSBPermissions = 0x00040000,
	fsSBSkipPackageContents = 0x00080000,
	fsSBSkipHiddenItems = 0x00100000,
	fsSBUserID = 0x00200000,
	fsSBGroupID = 0x00400000
};

enum {
	fsSBPartialNameBit = 0,
	fsSBFullNameBit = 1,
	fsSBFlAttribBit = 2,
	fsSBFlFndrInfoBit = 3,
	fsSBFlLgLenBit = 5,
	fsSBFlPyLenBit = 6,
	fsSBFlRLgLenBit = 7,
	fsSBFlRPyLenBit = 8,
	fsSBFlCrDatBit = 9,
	fsSBFlMdDatBit = 10,
	fsSBFlBkDatBit = 11,
	fsSBFlXFndrInfoBit = 12,
	fsSBFlParIDBit = 13,
	fsSBNegateBit = 14,
	fsSBDrUsrWdsBit = 3,
	fsSBDrNmFlsBit = 4,
	fsSBDrCrDatBit = 9,
	fsSBDrMdDatBit = 10,
	fsSBDrBkDatBit = 11,
	fsSBDrFndrInfoBit = 12,
	fsSBDrParIDBit = 13,
	fsSBNodeIDBit = 15,
	fsSBAttributeModDateBit = 16,
	fsSBAccessDateBit = 17,
	fsSBPermissionsBit = 18,
	fsSBSkipPackageContentsBit = 19,
	fsSBSkipHiddenItemsBit = 20,
	fsSBUserIDBit = 21,
	fsSBGroupIDBit = 22
};

// The criteria of FSCatalogSearch and PBCatalogSearch (searchBits are the fsSB constants).
struct FSSearchParams {
	Duration searchTime;
	OptionBits searchBits;
	UniCharCount searchNameLength;
	const UniChar* searchName;
	FSCatalogInfo* searchInfo1; // values and lower bounds
	FSCatalogInfo* searchInfo2; // masks and upper bounds
};
typedef struct FSSearchParams FSSearchParams;
typedef FSSearchParams* FSSearchParamsPtr;

// The parameter block of the iterator, bulk catalog information and catalog search calls
#pragma pack(push, 2)
struct FSCatalogBulkParam {
	QElemPtr qLink;
	SInt16 qType;
	SInt16 ioTrap;
	Ptr ioCmdAddr;
	IOCompletionUPP ioCompletion;
	volatile OSErr ioResult;
	Boolean containerChanged;
	UInt8 reserved;
	FSIteratorFlags iteratorFlags;
	FSIterator iterator;
	const FSRef* container;
	ItemCount maximumItems;
	ItemCount actualItems;
	FSCatalogInfoBitmap whichInfo;
	FSCatalogInfo* catalogInfo;
	FSRef* refs;
	FSSpec* specs;
	HFSUniStr255* names;
	const FSSearchParams* searchParams;
};
#pragma pack(pop)
typedef struct FSCatalogBulkParam FSCatalogBulkParam;
typedef FSCatalogBulkParam* FSCatalogBulkParamPtr;

// Which FSVolumeInfo fields FSGetVolumeInfo fills (FSVolumeInfoBitmap).
enum {
	kFSVolInfoNone = 0x0000,
	kFSVolInfoCreateDate = 0x0001,
	kFSVolInfoModDate = 0x0002,
	kFSVolInfoBackupDate = 0x0004,
	kFSVolInfoCheckedDate = 0x0008,
	kFSVolInfoFileCount = 0x0010,
	kFSVolInfoDirCount = 0x0020,
	kFSVolInfoSizes = 0x0040,
	kFSVolInfoBlocks = 0x0080,
	kFSVolInfoNextAlloc = 0x0100,
	kFSVolInfoRsrcClump = 0x0200,
	kFSVolInfoDataClump = 0x0400,
	kFSVolInfoNextID = 0x0800,
	kFSVolInfoFinderInfo = 0x1000,
	kFSVolInfoFlags = 0x2000,
	kFSVolInfoFSInfo = 0x4000,
	kFSVolInfoDriveInfo = 0x8000,
	kFSVolInfoGettableInfo = 0xFFFF,
	kFSVolInfoSettableInfo = 0x3004
};

// FSVolumeInfo.flags bits.
enum {
	kFSVolFlagDefaultVolumeMask = 0x0020,
	kFSVolFlagFilesOpenMask = 0x0040,
	kFSVolFlagHardwareLockedMask = 0x0080,
	kFSVolFlagJournalingActiveMask = 0x4000,
	kFSVolFlagSoftwareLockedMask = 0x8000
};

enum {
	kFSEjectVolumeForceEject = (1 << 0)
};

enum {
	kFSUnmountVolumeForceUnmount = (1 << 0)
};

#pragma pack(push, 2)
typedef struct FSVolumeInfo {
	UTCDateTime createDate;
	UTCDateTime modifyDate;
	UTCDateTime backupDate;
	UTCDateTime checkedDate;
	UInt32 fileCount;
	UInt32 folderCount;
	UInt64 totalBytes;
	UInt64 freeBytes;
	UInt32 blockSize;
	UInt32 totalBlocks;
	UInt32 freeBlocks;
	UInt32 nextAllocation;
	UInt32 rsrcClumpSize;
	UInt32 dataClumpSize;
	UInt32 nextCatalogID;
	UInt8 finderInfo[32];
	UInt16 flags;
	UInt16 filesystemID;
	UInt16 signature;
	UInt16 driveNumber;
	FSIORefNum driverRefNum;
} FSVolumeInfo;
#pragma pack(pop)

OSErr FSGetDataForkName(HFSUniStr255* dataForkName);
OSErr FSGetResourceForkName(HFSUniStr255* rsrcForkName);

enum
{
	kFSAllocDefaultFlags = 0x0000,
	kFSAllocAllOrNothingMask = 0x0001,
	kFSAllocContiguousMask = 0x0002,
	kFSAllocNoRoundUpMask = 0x0004,
};

OSErr FSOpenFork(const FSRef* ref, UniCharCount forkNameLength, const UniChar* forkName, SInt8 permissions, FSIORefNum* forkRefNum);
OSErr FSGetForkSize(FSIORefNum forkRefNum, SInt64* forkSize);
OSErr FSCloseFork(FSIORefNum forkRefNum);

OSErr FSReadFork(FSIORefNum forkRefNum, UInt16 positionMode, SInt64 positionOffset, ByteCount requestCount, void* buffer, ByteCount* actualCount);
OSErr FSWriteFork(FSIORefNum forkRefNum, UInt16 positionMode, SInt64 positionOffset, ByteCount requestCount, const void* buffer, ByteCount* actualCount);
OSErr FSSetForkSize(FSIORefNum forkRefNum, UInt16 positionMode, SInt64 positionOffset);
OSErr FSAllocateFork(FSIORefNum forkRefNum, FSAllocationFlags flags, UInt16 positionMode, SInt64 positionOffset, UInt64 requestCount, UInt64* actualCount);
#if !__LP64__
OSErr SetFPos(FSIORefNum refNum, SInt16 posMode, SInt32 posOff);
#endif

OSErr FSGetForkPosition(FSIORefNum forkRefNum, SInt64* position);
OSErr FSSetForkPosition(FSIORefNum forkRefNum, UInt16 positionMode, SInt64 positionOffset);

OSErr FSOpenIterator(const FSRef* container, FSIteratorFlags iteratorFlags, FSIterator* iterator);
OSErr FSCloseIterator(FSIterator iterator);
OSErr FSGetCatalogInfoBulk(FSIterator iterator, ItemCount maximumObjects, ItemCount* actualObjects, Boolean* containerChanged, FSCatalogInfoBitmap whichInfo, FSCatalogInfo* catalogInfos, FSRef* refs, FSSpecPtr specs, HFSUniStr255* names);
OSErr FSCatalogSearch(FSIterator iterator, const FSSearchParams* searchCriteria, ItemCount maximumObjects, ItemCount* actualObjects, Boolean* containerChanged, FSCatalogInfoBitmap whichInfo, FSCatalogInfo* catalogInfos, FSRef* refs, FSSpecPtr specs, HFSUniStr255* names);
OSErr PBOpenIteratorSync(FSCatalogBulkParam* paramBlock);
void PBOpenIteratorAsync(FSCatalogBulkParam* paramBlock);
OSErr PBCloseIteratorSync(FSCatalogBulkParam* paramBlock);
void PBCloseIteratorAsync(FSCatalogBulkParam* paramBlock);
OSErr PBGetCatalogInfoBulkSync(FSCatalogBulkParam* paramBlock);
void PBGetCatalogInfoBulkAsync(FSCatalogBulkParam* paramBlock);
OSErr PBCatalogSearchSync(FSCatalogBulkParam* paramBlock);
void PBCatalogSearchAsync(FSCatalogBulkParam* paramBlock);

OSStatus FSEjectVolumeSync(FSVolumeRefNum vRefNum, OptionBits flags, pid_t* dissenter);
OSStatus FSUnmountVolumeSync(FSVolumeRefNum vRefNum, OptionBits flags, pid_t* dissenter);
OSStatus FSFlushVolume(FSVolumeRefNum vRefNum);

OSErr FSGetVolumeInfo(FSVolumeRefNum volume, ItemCount volumeIndex, FSVolumeRefNum *actualVolume, FSVolumeInfoBitmap whichInfo, FSVolumeInfo *info, HFSUniStr255 *volumeName, FSRef *rootDirectory);

OSStatus FSCopyURLForVolume(FSVolumeRefNum vRefNum, CFURLRef* url);
typedef struct __DADisk* DADiskRef;
OSStatus FSCopyDiskIDForVolume(FSVolumeRefNum vRefNum, CFStringRef* diskID);
OSStatus FSGetVolumeForDiskID(CFStringRef diskID, FSVolumeRefNum* vRefNum);
OSStatus FSCopyDADiskForVolume(FSVolumeRefNum vRefNum, DADiskRef* disk);
OSStatus FSGetVolumeForDADisk(DADiskRef disk, FSVolumeRefNum* vRefNum);

typedef UInt32 FSMountStatus;
typedef UInt32 FSUnmountStatus;
typedef UInt32 FSEjectStatus;
enum {
	kAsyncMountInProgress = 1, kAsyncMountComplete = 2,
	kAsyncUnmountInProgress = 3, kAsyncUnmountComplete = 4,
	kAsyncEjectInProgress = 5, kAsyncEjectComplete = 6
};
enum {
	kFSMountServerMarkDoNotDisplay = 1,
	kFSMountServerMountWithoutNotification = 2,
	kFSMountServerMountOnMountDir = 4
};
typedef struct OpaqueFSVolumeOperation* FSVolumeOperation;
typedef void (*FSVolumeMountProcPtr)(FSVolumeOperation, void*, OSStatus, FSVolumeRefNum);
typedef void (*FSVolumeUnmountProcPtr)(FSVolumeOperation, void*, OSStatus, FSVolumeRefNum, pid_t);
typedef void (*FSVolumeEjectProcPtr)(FSVolumeOperation, void*, OSStatus, FSVolumeRefNum, pid_t);
typedef FSVolumeMountProcPtr FSVolumeMountUPP;
typedef FSVolumeUnmountProcPtr FSVolumeUnmountUPP;
typedef FSVolumeEjectProcPtr FSVolumeEjectUPP;
FSVolumeMountUPP NewFSVolumeMountUPP(FSVolumeMountProcPtr userRoutine);
FSVolumeUnmountUPP NewFSVolumeUnmountUPP(FSVolumeUnmountProcPtr userRoutine);
FSVolumeEjectUPP NewFSVolumeEjectUPP(FSVolumeEjectProcPtr userRoutine);
void DisposeFSVolumeMountUPP(FSVolumeMountUPP userUPP);
void DisposeFSVolumeUnmountUPP(FSVolumeUnmountUPP userUPP);
void DisposeFSVolumeEjectUPP(FSVolumeEjectUPP userUPP);
void InvokeFSVolumeMountUPP(FSVolumeOperation volumeOp, void* clientData, OSStatus err, FSVolumeRefNum mountedVolumeRefNum, FSVolumeMountUPP userUPP);
void InvokeFSVolumeUnmountUPP(FSVolumeOperation volumeOp, void* clientData, OSStatus err, FSVolumeRefNum volumeRefNum, pid_t dissenter, FSVolumeUnmountUPP userUPP);
void InvokeFSVolumeEjectUPP(FSVolumeOperation volumeOp, void* clientData, OSStatus err, FSVolumeRefNum volumeRefNum, pid_t dissenter, FSVolumeEjectUPP userUPP);
OSStatus FSCreateVolumeOperation(FSVolumeOperation* volumeOp);
OSStatus FSDisposeVolumeOperation(FSVolumeOperation volumeOp);
OSStatus FSMountLocalVolumeSync(CFStringRef diskID, CFURLRef mountDir, FSVolumeRefNum *mountedVolumeRefNum, OptionBits flags);
OSStatus FSMountLocalVolumeAsync(CFStringRef diskID, CFURLRef mountDir, FSVolumeOperation volumeOp, void *clientData, OptionBits flags, FSVolumeMountUPP callback, CFRunLoopRef runloop, CFStringRef runloopMode);
OSStatus FSMountServerVolumeSync(CFURLRef url, CFURLRef mountDir, CFStringRef user, CFStringRef password, FSVolumeRefNum *mountedVolumeRefNum, OptionBits flags);
OSStatus FSMountServerVolumeAsync(CFURLRef url, CFURLRef mountDir, CFStringRef user, CFStringRef password, FSVolumeOperation volumeOp, void *clientData, OptionBits flags, FSVolumeMountUPP callback, CFRunLoopRef runloop, CFStringRef runloopMode);
OSStatus FSGetAsyncMountStatus(FSVolumeOperation volumeOp, FSMountStatus *status, OSStatus *volumeOpStatus, FSVolumeRefNum *mountedVolumeRefNum, void **clientData);
OSStatus FSUnmountVolumeAsync(FSVolumeRefNum vRefNum, OptionBits flags, FSVolumeOperation volumeOp, void *clientData, FSVolumeUnmountUPP callback, CFRunLoopRef runloop, CFStringRef runloopMode);
OSStatus FSGetAsyncUnmountStatus(FSVolumeOperation volumeOp, FSUnmountStatus *status, OSStatus *volumeOpStatus, FSVolumeRefNum *volumeRefNum, pid_t *dissenter, void **clientData);
OSStatus FSCancelVolumeOperation(FSVolumeOperation volumeOp);
OSStatus FSEjectVolumeAsync(FSVolumeRefNum vRefNum, OptionBits flags, FSVolumeOperation volumeOp, void *clientData, FSVolumeEjectUPP callback, CFRunLoopRef runloop, CFStringRef runloopMode);
OSStatus FSGetAsyncEjectStatus(FSVolumeOperation volumeOp, FSEjectStatus *status, OSStatus *volumeOpStatus, FSVolumeRefNum *volumeRefNum, pid_t *dissenter, void **clientData);

typedef struct __FSFileOperation* FSFileOperationRef;
typedef UInt32 FSFileOperationStage;
enum {
	kFSOperationStageUndefined,
	kFSOperationStagePreflighting,
	kFSOperationStageRunning,
	kFSOperationStageComplete
};

#pragma pack(push, 2)
typedef struct FSFileOperationClientContext {
	CFIndex version;
	void* info;
	CFAllocatorRetainCallBack retain;
	CFAllocatorReleaseCallBack release;
	CFAllocatorCopyDescriptionCallBack copyDescription;
} FSFileOperationClientContext;
#pragma pack(pop)
typedef void (*FSFileOperationStatusProcPtr)(FSFileOperationRef, const FSRef*, FSFileOperationStage, OSStatus, CFDictionaryRef, void*);
typedef void (*FSPathFileOperationStatusProcPtr)(FSFileOperationRef, const char*, FSFileOperationStage, OSStatus, CFDictionaryRef, void*);
CFTypeID FSFileOperationGetTypeID(void);
FSFileOperationRef FSFileOperationCreate(CFAllocatorRef alloc);
OSStatus FSFileOperationScheduleWithRunLoop(FSFileOperationRef fileOp, CFRunLoopRef runLoop, CFStringRef runLoopMode);
OSStatus FSFileOperationUnscheduleFromRunLoop(FSFileOperationRef fileOp, CFRunLoopRef runLoop, CFStringRef runLoopMode);
OSStatus FSCopyObjectAsync(FSFileOperationRef fileOp, const FSRef *source, const FSRef *destDir, CFStringRef destName, OptionBits flags, FSFileOperationStatusProcPtr callback, CFTimeInterval statusChangeInterval, FSFileOperationClientContext *clientContext);
OSStatus FSMoveObjectAsync(FSFileOperationRef fileOp, const FSRef *source, const FSRef *destDir, CFStringRef destName, OptionBits flags, FSFileOperationStatusProcPtr callback, CFTimeInterval statusChangeInterval, FSFileOperationClientContext *clientContext);
OSStatus FSPathCopyObjectAsync(FSFileOperationRef fileOp, const char *sourcePath, const char *destDirPath, CFStringRef destName, OptionBits flags, FSPathFileOperationStatusProcPtr callback, CFTimeInterval statusChangeInterval, FSFileOperationClientContext *clientContext);
OSStatus FSPathMoveObjectAsync(FSFileOperationRef fileOp, const char *sourcePath, const char *destDirPath, CFStringRef destName, OptionBits flags, FSPathFileOperationStatusProcPtr callback, CFTimeInterval statusChangeInterval, FSFileOperationClientContext *clientContext);
OSStatus FSFileOperationCancel(FSFileOperationRef fileOp);
OSStatus FSFileOperationCopyStatus(FSFileOperationRef fileOp, FSRef *currentItem, FSFileOperationStage *stage, OSStatus *error, CFDictionaryRef *statusDictionary, void **info);
OSStatus FSPathFileOperationCopyStatus(FSFileOperationRef fileOp, char **currentItem, FSFileOperationStage *stage, OSStatus *error, CFDictionaryRef *statusDictionary, void **info);


#if !__LP64__
typedef struct FSPermissionInfo FSPermissionInfo;

CFTypeID FSFileSecurityGetTypeID(void);
FSFileSecurityRef FSFileSecurityCreate(CFAllocatorRef alloc);
FSFileSecurityRef FSFileSecurityCreateWithFSPermissionInfo(CFAllocatorRef alloc, const FSPermissionInfo* permissions);
FSFileSecurityRef FSFileSecurityRefCreateCopy(CFAllocatorRef alloc, FSFileSecurityRef fileSec);
OSStatus FSFileSecurityGetOwnerUUID(FSFileSecurityRef fileSec, CFUUIDBytes* owner);
OSStatus FSFileSecuritySetOwnerUUID(FSFileSecurityRef fileSec, const CFUUIDBytes* owner);
OSStatus FSFileSecurityGetGroupUUID(FSFileSecurityRef fileSec, CFUUIDBytes* group);
OSStatus FSFileSecuritySetGroupUUID(FSFileSecurityRef fileSec, const CFUUIDBytes* group);
OSStatus FSFileSecurityCopyAccessControlList(FSFileSecurityRef fileSec, acl_t* accessControlList);
OSStatus FSFileSecuritySetAccessControlList(FSFileSecurityRef fileSec, acl_t accessControlList);
OSStatus FSFileSecurityGetOwner(FSFileSecurityRef fileSec, UInt32* owner);
OSStatus FSFileSecuritySetOwner(FSFileSecurityRef fileSec, UInt32 owner);
OSStatus FSFileSecurityGetGroup(FSFileSecurityRef fileSec, UInt32* group);
OSStatus FSFileSecuritySetGroup(FSFileSecurityRef fileSec, UInt32 group);
OSStatus FSFileSecurityGetMode(FSFileSecurityRef fileSec, UInt16* mode);
OSStatus FSFileSecuritySetMode(FSFileSecurityRef fileSec, UInt16 mode);
#endif


// Version 1 to 5 layouts of the buffer PBHGetVolParmsSync fills; the version is in vMVersion.
#pragma pack(push, 2)
struct GetVolParmsInfoBuffer {
	SInt16 vMVersion;
	SInt32 vMAttrib;
	Handle vMLocalHand;
	SInt32 vMServerAdr;
	SInt32 vMVolumeGrade;
	SInt16 vMForeignPrivID;
	SInt32 vMExtendedAttributes;
	void* vMDeviceID;
	UniCharCount vMMaxNameLength;
};
typedef struct GetVolParmsInfoBuffer GetVolParmsInfoBuffer;
#pragma pack(pop)

// Fills as much of the buffer as bufferSize allows with the volume's parameters.
OSStatus FSGetVolumeParms(FSVolumeRefNum volume, GetVolParmsInfoBuffer* buffer, ByteCount bufferSize);

// Volume attribute bits of GetVolParmsInfoBuffer.vMAttrib.
enum {
	bLimitFCBs = 31,
	bLocalWList = 30,
	bNoMiniFndr = 29,
	bNoVNEdit = 28,
	bNoLclSync = 27,
	bTrshOffLine = 26,
	bNoSwitchTo = 25,
	bNoDeskItems = 20,
	bNoBootBlks = 19,
	bAccessCntl = 18,
	bNoSysDir = 17,
	bHasExtFSVol = 16,
	bHasOpenDeny = 15,
	bHasCopyFile = 14,
	bHasMoveRename = 13,
	bHasDesktopMgr = 12,
	bHasShortName = 11,
	bHasFolderLock = 10,
	bHasPersonalAccessPrivileges = 9,
	bHasUserGroupList = 8,
	bHasCatSearch = 7,
	bHasFileIDs = 6,
	bHasBTreeMgr = 5,
	bHasBlankAccessPrivileges = 4,
	bSupportsAsyncRequests = 3,
	bSupportsTrashVolumeCache = 2
};

// Bits of vMExtendedAttributes of the volume parameters
enum {
	bSupportsFSCatalogSearch = 2
};

// The I/O flavour of the legacy File Manager parameter block; PBHGetVolParmsSync reads the
// buffer fields and writes ioActCount.
#pragma pack(push, 2)
struct HIOParam {
	QElemPtr qLink;
	SInt16 qType;
	SInt16 ioTrap;
	Ptr ioCmdAddr;
	IOCompletionUPP ioCompletion;
	volatile OSErr ioResult;
	StringPtr ioNamePtr;
	FSVolumeRefNum ioVRefNum;
	FSIORefNum ioRefNum;
	SInt8 ioVersNum;
	SInt8 ioPermssn;
	Ptr ioMisc;
	Ptr ioBuffer;
	SInt32 ioReqCount;
	SInt32 ioActCount;
	SInt16 ioPosMode;
	SInt32 ioPosOffset;
};
#pragma pack(pop)
typedef struct HIOParam HIOParam;
typedef HIOParam* HIOParamPtr;

#if __LP64__
// Only the I/O member is declared; the other blocks do not exist in the 64-bit interfaces. The padding
// keeps the size at least as large as theirs.
#pragma pack(push, 2)
union HParamBlockRec {
	HIOParam ioParam;
	char reserved[256];
};
typedef union HParamBlockRec HParamBlockRec;
#pragma pack(pop)
typedef HParamBlockRec* HParmBlkPtr;
#else
// The 32-bit interfaces declare the whole union below, after the Finder information structures it uses.
typedef union HParamBlockRec HParamBlockRec;
typedef HParamBlockRec* HParmBlkPtr;
typedef union ParamBlockRec ParamBlockRec;
typedef ParamBlockRec* ParmBlkPtr;
#endif

OSErr PBHGetVolParmsSync(HParmBlkPtr paramBlock);

enum {
	kFSFileOperationDefaultOptions = 0,
	kFSFileOperationOverwrite = 1,
	kFSFileOperationSkipSourcePermissionCheck = 2,
	kFSFileOperationSkipSourcePermissionErrors = kFSFileOperationSkipSourcePermissionCheck,
	kFSFileOperationDoNotMoveAcrossVolumes = 4,
	kFSFileOperationSkipPreflight = 8
};

OSStatus FSCopyObjectSync(const FSRef *source, const FSRef *destinationDir, CFStringRef copyName, FSRef *newRef, OptionBits options);
OSStatus FSMoveObjectSync(const FSRef *source, const FSRef *destinationDir, CFStringRef moveName, FSRef *newRef, OptionBits options);
OSStatus FSMoveObjectToTrashSync(const FSRef *source, FSRef *target, OptionBits options);
OSStatus FSPathCopyObjectSync(const char *sourcePath, const char *destDirPath, CFStringRef destName,
	char **targetPath, OptionBits options);
OSStatus FSPathMoveObjectSync(const char *sourcePath, const char *destDirPath, CFStringRef destName,
	char **targetPath, OptionBits options);

OSErr FSCreateFileUnicode(const FSRef* parentRef, UniCharCount nameLength, const UniChar* name,
	FSCatalogInfoBitmap whichInfo, const FSCatalogInfo* catalogInfo, FSRef* newRef, FSSpecPtr newSpec);
OSStatus FSMakeFSRefUnicode(const FSRef* parentRef, UniCharCount nameLength, const UniChar* name,
	TextEncoding textEncodingHint, FSRef* newRef);
CFStringRef FSCreateStringFromHFSUniStr(CFAllocatorRef alloc, const HFSUniStr255* uniStr);
OSStatus FSGetHFSUniStrFromString(CFStringRef theString, HFSUniStr255* theOutString);

#if !__LP64__
// The Finder information of a file
#pragma pack(push, 2)
struct FInfo {
	OSType fdType;
	OSType fdCreator;
	UInt16 fdFlags;
	Point fdLocation;
	SInt16 fdFldr;
};
#pragma pack(pop)
typedef struct FInfo FInfo;

// The FSSpec calls of the 32-bit File Manager
OSErr FSMakeFSSpec(FSVolumeRefNum vRefNum, SInt32 dirID, ConstStr255Param fileName, FSSpec* spec);
OSStatus FSpMakeFSRef(const FSSpec* source, struct FSRef* newRef);
OSErr FSpCreate(const FSSpec* spec, OSType creator, OSType fileType, ScriptCode scriptTag);
OSErr FSpDelete(const FSSpec* spec);
OSErr FSpGetFInfo(const FSSpec* spec, FInfo* fndrInfo);
OSErr FSpSetFInfo(const FSSpec* spec, const FInfo* fndrInfo);
OSErr FSpOpenDF(const FSSpec* spec, SInt8 permission, FSIORefNum* refNum);
OSErr FSpOpenRF(const FSSpec* spec, SInt8 permission, FSIORefNum* refNum);
OSErr FSRead(FSIORefNum refNum, long* count, void* buffPtr);
OSErr FSWrite(FSIORefNum refNum, long* count, const void* buffPtr);
OSErr GetEOF(FSIORefNum refNum, long* logEOF);
OSErr SetEOF(FSIORefNum refNum, long logEOF);
OSErr GetFPos(FSIORefNum refNum, long* filePos);
OSErr FSClose(FSIORefNum refNum);

#pragma pack(push, 2)

struct FXInfo {
	SInt16 fdIconID;
	SInt16 fdReserved[3];
	SInt8 fdScript;
	SInt8 fdXFlags;
	SInt16 fdComment;
	SInt32 fdPutAway;
};
typedef struct FXInfo FXInfo;

struct DInfo {
	Rect frRect;
	UInt16 frFlags;
	Point frLocation;
	SInt16 frView;
};
typedef struct DInfo DInfo;

struct DXInfo {
	Point frScroll;
	SInt32 frOpenChain;
	SInt8 frScript;
	SInt8 frXFlags;
	SInt16 frComment;
	SInt32 frPutAway;
};
typedef struct DXInfo DXInfo;

#define HFS_PB_HEADER \
	QElemPtr qLink; \
	SInt16 qType; \
	SInt16 ioTrap; \
	Ptr ioCmdAddr; \
	IOCompletionUPP ioCompletion; \
	volatile OSErr ioResult; \
	StringPtr ioNamePtr; \
	FSVolumeRefNum ioVRefNum

struct IOParam {
	HFS_PB_HEADER;
	FSIORefNum ioRefNum;
	SInt8 ioVersNum;
	SInt8 ioPermssn;
	Ptr ioMisc;
	Ptr ioBuffer;
	SInt32 ioReqCount;
	SInt32 ioActCount;
	SInt16 ioPosMode;
	SInt32 ioPosOffset;
};
typedef struct IOParam IOParam;
typedef IOParam* IOParamPtr;

struct FileParam {
	HFS_PB_HEADER;
	FSIORefNum ioFRefNum;
	SInt8 ioFVersNum;
	SInt8 filler1;
	SInt16 ioFDirIndex;
	SInt8 ioFlAttrib;
	SInt8 ioFlVersNum;
	FInfo ioFlFndrInfo;
	UInt32 ioFlNum;
	UInt16 ioFlStBlk;
	SInt32 ioFlLgLen;
	SInt32 ioFlPyLen;
	UInt16 ioFlRStBlk;
	SInt32 ioFlRLgLen;
	SInt32 ioFlRPyLen;
	UInt32 ioFlCrDat;
	UInt32 ioFlMdDat;
};
typedef struct FileParam FileParam;
typedef FileParam* FileParamPtr;

struct VolumeParam {
	HFS_PB_HEADER;
	UInt32 filler2;
	SInt16 ioVolIndex;
	UInt32 ioVCrDate;
	UInt32 ioVLsBkUp;
	UInt16 ioVAtrb;
	UInt16 ioVNmFls;
	UInt16 ioVDirSt;
	SInt16 ioVBlLn;
	UInt16 ioVNmAlBlks;
	UInt32 ioVAlBlkSiz;
	UInt32 ioVClpSiz;
	UInt16 ioAlBlSt;
	UInt32 ioVNxtFNum;
	UInt16 ioVFrBlk;
};
typedef struct VolumeParam VolumeParam;
typedef VolumeParam* VolumeParamPtr;

union ParamBlockRec {
	IOParam ioParam;
	FileParam fileParam;
	VolumeParam volumeParam;
};

struct HFileInfo {
	HFS_PB_HEADER;
	FSIORefNum ioFRefNum;
	SInt8 ioFVersNum;
	SInt8 filler1;
	SInt16 ioFDirIndex;
	SInt8 ioFlAttrib;
	SInt8 ioACUser;
	FInfo ioFlFndrInfo;
	SInt32 ioDirID;
	UInt16 ioFlStBlk;
	SInt32 ioFlLgLen;
	SInt32 ioFlPyLen;
	UInt16 ioFlRStBlk;
	SInt32 ioFlRLgLen;
	SInt32 ioFlRPyLen;
	UInt32 ioFlCrDat;
	UInt32 ioFlMdDat;
	UInt32 ioFlBkDat;
	FXInfo ioFlXFndrInfo;
	SInt32 ioFlParID;
	SInt32 ioFlClpSiz;
};
typedef struct HFileInfo HFileInfo;

struct DirInfo {
	HFS_PB_HEADER;
	FSIORefNum ioFRefNum;
	SInt8 ioFVersNum;
	SInt8 filler1;
	SInt16 ioFDirIndex;
	SInt8 ioFlAttrib;
	SInt8 ioACUser;
	DInfo ioDrUsrWds;
	SInt32 ioDrDirID;
	UInt16 ioDrNmFls;
	SInt16 filler3[9];
	UInt32 ioDrCrDat;
	UInt32 ioDrMdDat;
	UInt32 ioDrBkDat;
	DXInfo ioDrFndrInfo;
	SInt32 ioDrParID;
};
typedef struct DirInfo DirInfo;

union CInfoPBRec {
	HFileInfo hFileInfo;
	DirInfo dirInfo;
};
typedef union CInfoPBRec CInfoPBRec;
typedef CInfoPBRec* CInfoPBPtr;

struct DTPBRec {
	HFS_PB_HEADER;
	FSIORefNum ioDTRefNum;
	SInt16 ioIndex;
	SInt32 ioTagInfo;
	Ptr ioDTBuffer;
	SInt32 ioDTReqCount;
	SInt32 ioDTActCount;
	SInt8 ioFiller1;
	UInt8 ioIconType;
	SInt16 ioFiller2;
	SInt32 ioDirID;
	OSType ioFileCreator;
	OSType ioFileType;
	SInt32 ioFiller3;
	SInt32 ioDTLgLen;
	SInt32 ioDTPyLen;
	SInt16 ioFiller4[14];
	SInt32 ioAPPLParID;
};
typedef struct DTPBRec DTPBRec;
typedef DTPBRec* DTPBPtr;

struct HFileParam {
	HFS_PB_HEADER;
	FSIORefNum ioFRefNum;
	SInt8 ioFVersNum;
	SInt8 filler1;
	SInt16 ioFDirIndex;
	SInt8 ioFlAttrib;
	SInt8 ioFlVersNum;
	FInfo ioFlFndrInfo;
	SInt32 ioDirID;
	UInt16 ioFlStBlk;
	SInt32 ioFlLgLen;
	SInt32 ioFlPyLen;
	UInt16 ioFlRStBlk;
	SInt32 ioFlRLgLen;
	SInt32 ioFlRPyLen;
	UInt32 ioFlCrDat;
	UInt32 ioFlMdDat;
};
typedef struct HFileParam HFileParam;
typedef HFileParam* HFileParamPtr;

struct HVolumeParam {
	HFS_PB_HEADER;
	SInt32 filler2;
	SInt16 ioVolIndex;
	UInt32 ioVCrDate;
	UInt32 ioVLsMod;
	SInt16 ioVAtrb;
	UInt16 ioVNmFls;
	UInt16 ioVBitMap;
	UInt16 ioAllocPtr;
	UInt16 ioVNmAlBlks;
	UInt32 ioVAlBlkSiz;
	UInt32 ioVClpSiz;
	UInt16 ioAlBlSt;
	UInt32 ioVNxtCNID;
	UInt16 ioVFrBlk;
	UInt16 ioVSigWord;
	SInt16 ioVDrvInfo;
	FSIORefNum ioVDRefNum;
	SInt16 ioVFSID;
	UInt32 ioVBkUp;
	SInt16 ioVSeqNum;
	UInt32 ioVWrCnt;
	UInt32 ioVFilCnt;
	UInt32 ioVDirCnt;
	SInt32 ioVFndrInfo[8];
};
typedef struct HVolumeParam HVolumeParam;
typedef HVolumeParam* HVolumeParamPtr;

struct XVolumeParam {
	HFS_PB_HEADER;
	UInt32 ioXVersion;
	SInt16 ioVolIndex;
	UInt32 ioVCrDate;
	UInt32 ioVLsMod;
	SInt16 ioVAtrb;
	UInt16 ioVNmFls;
	UInt16 ioVBitMap;
	UInt16 ioAllocPtr;
	UInt16 ioVNmAlBlks;
	UInt32 ioVAlBlkSiz;
	UInt32 ioVClpSiz;
	UInt16 ioAlBlSt;
	UInt32 ioVNxtCNID;
	UInt16 ioVFrBlk;
	UInt16 ioVSigWord;
	SInt16 ioVDrvInfo;
	SInt16 ioVDRefNum;
	SInt16 ioVFSID;
	UInt32 ioVBkUp;
	SInt16 ioVSeqNum;
	UInt32 ioVWrCnt;
	UInt32 ioVFilCnt;
	UInt32 ioVDirCnt;
	SInt32 ioVFndrInfo[8];
	UInt64 ioVTotalBytes;
	UInt64 ioVFreeBytes;
};
typedef struct XVolumeParam XVolumeParam;
typedef XVolumeParam* XVolumeParamPtr;

struct AccessParam {
	HFS_PB_HEADER;
	SInt16 ioRefNum;
	SInt16 ioDenyModes;
	SInt16 filler4;
	SInt8 filler5;
	SInt8 ioACUser;
	SInt32 filler6;
	SInt32 ioACOwnerID;
	SInt32 ioACGroupID;
	SInt32 ioACAccess;
	SInt32 ioDirID;
};
typedef struct AccessParam AccessParam;
typedef AccessParam* AccessParamPtr;

struct ObjParam {
	HFS_PB_HEADER;
	SInt16 filler7;
	SInt16 ioObjType;
	StringPtr ioObjNamePtr;
	SInt32 ioObjID;
};
typedef struct ObjParam ObjParam;
typedef ObjParam* ObjParamPtr;

struct CopyParam {
	HFS_PB_HEADER;
	FSVolumeRefNum ioDstVRefNum;
	SInt16 filler8;
	StringPtr ioNewName;
	StringPtr ioCopyName;
	SInt32 ioNewDirID;
	SInt32 filler14;
	SInt32 filler15;
	SInt32 ioDirID;
};
typedef struct CopyParam CopyParam;
typedef CopyParam* CopyParamPtr;

struct WDParam {
	HFS_PB_HEADER;
	SInt16 ioWDCreated;
	SInt16 ioWDIndex;
	SInt32 ioWDProcID;
	SInt16 ioWDVRefNum;
	SInt16 filler10;
	SInt32 filler11;
	SInt32 filler12;
	SInt32 filler13;
	SInt32 ioWDDirID;
};
typedef struct WDParam WDParam;
typedef WDParam* WDParamPtr;

struct FIDParam {
	HFS_PB_HEADER;
	SInt32 filler14;
	StringPtr ioDestNamePtr;
	SInt32 filler15;
	SInt32 ioDestDirID;
	SInt32 filler16;
	SInt32 filler17;
	SInt32 ioSrcDirID;
	SInt16 filler18;
	SInt32 ioFileID;
};
typedef struct FIDParam FIDParam;
typedef FIDParam* FIDParamPtr;

struct ForeignPrivParam {
	HFS_PB_HEADER;
	SInt32 ioFiller21;
	SInt32 ioFiller22;
	Ptr ioForeignPrivBuffer;
	SInt32 ioForeignPrivActCount;
	SInt32 ioForeignPrivReqCount;
	SInt32 ioFiller23;
	SInt32 ioForeignPrivDirID;
	SInt32 ioForeignPrivInfo1;
	SInt32 ioForeignPrivInfo2;
	SInt32 ioForeignPrivInfo3;
	SInt32 ioForeignPrivInfo4;
};
typedef struct ForeignPrivParam ForeignPrivParam;
typedef ForeignPrivParam* ForeignPrivParamPtr;

struct CSParam {
	HFS_PB_HEADER;
	FSSpecPtr ioMatchPtr;
	SInt32 ioReqMatchCount;
	SInt32 ioActMatchCount;
	SInt32 ioSearchBits;
	CInfoPBPtr ioSearchInfo1;
	CInfoPBPtr ioSearchInfo2;
	SInt32 ioSearchTime;
	CatPositionRec ioCatPosition;
	Ptr ioOptBuffer;
	SInt32 ioOptBufSize;
};
typedef struct CSParam CSParam;
typedef CSParam* CSParamPtr;

struct CMovePBRec {
	HFS_PB_HEADER;
	SInt32 filler1;
	StringPtr ioNewName;
	SInt32 filler2;
	SInt32 ioNewDirID;
	SInt32 filler3[2];
	SInt32 ioDirID;
};
typedef struct CMovePBRec CMovePBRec;
typedef CMovePBRec* CMovePBPtr;

struct WDPBRec {
	HFS_PB_HEADER;
	SInt16 filler1;
	SInt16 ioWDIndex;
	SInt32 ioWDProcID;
	SInt16 ioWDVRefNum;
	SInt16 filler2[7];
	SInt32 ioWDDirID;
};
typedef struct WDPBRec WDPBRec;
typedef WDPBRec* WDPBPtr;

struct FCBPBRec {
	HFS_PB_HEADER;
	FSIORefNum ioRefNum;
	SInt16 filler;
	SInt16 ioFCBIndx;
	SInt16 filler1;
	SInt32 ioFCBFlNm;
	SInt16 ioFCBFlags;
	UInt16 ioFCBStBlk;
	SInt32 ioFCBEOF;
	SInt32 ioFCBPLen;
	SInt32 ioFCBCrPs;
	FSVolumeRefNum ioFCBVRefNum;
	SInt32 ioFCBClpSiz;
	SInt32 ioFCBParID;
};
typedef struct FCBPBRec FCBPBRec;
typedef FCBPBRec* FCBPBPtr;

#undef HFS_PB_HEADER

union HParamBlockRec {
	HIOParam ioParam;
	HFileParam fileParam;
	HVolumeParam volumeParam;
	AccessParam accessParam;
	ObjParam objParam;
	CopyParam copyParam;
	WDParam wdParam;
	FIDParam fidParam;
	CSParam csParam;
	ForeignPrivParam foreignPrivParam;
};
typedef union HParamBlockRec HParamBlockRec;
typedef HParamBlockRec* HParmBlkPtr;
#pragma pack(pop)


// The Async forms in this group queue the call for a worker thread; ioResult is 1 until it has finished.
typedef void (*IOCompletionProcPtr)(ParmBlkPtr paramBlock);
IOCompletionUPP NewIOCompletionUPP(IOCompletionProcPtr userRoutine);
void DisposeIOCompletionUPP(IOCompletionUPP userUPP);
void InvokeIOCompletionUPP(ParmBlkPtr paramBlock, IOCompletionUPP userUPP);
OSErr PBMakeFSSpecSync(HParmBlkPtr paramBlock);
OSErr PBHGetVolParmsAsync(HParmBlkPtr paramBlock);
OSErr PBFlushVolAsync(ParmBlkPtr paramBlock);
OSErr PBHOpenDenyAsync(HParmBlkPtr paramBlock);
OSErr PBHOpenRFDenyAsync(HParmBlkPtr paramBlock);
OSErr PBHGetDirAccessAsync(HParmBlkPtr paramBlock);
OSErr PBHSetDirAccessAsync(HParmBlkPtr paramBlock);
OSErr PBHMapIDAsync(HParmBlkPtr paramBlock);
OSErr PBHMapNameAsync(HParmBlkPtr paramBlock);
OSErr PBHCopyFileAsync(HParmBlkPtr paramBlock);
OSErr PBCreateFileIDRefAsync(HParmBlkPtr paramBlock);
OSErr PBResolveFileIDRefAsync(HParmBlkPtr paramBlock);
OSErr PBDeleteFileIDRefAsync(HParmBlkPtr paramBlock);
OSErr PBXGetVolInfoAsync(XVolumeParamPtr paramBlock);
OSErr PBAllocateAsync(ParmBlkPtr paramBlock);
OSErr PBLockRangeAsync(ParmBlkPtr paramBlock);
OSErr PBUnlockRangeAsync(ParmBlkPtr paramBlock);
OSErr PBHSetVolAsync(WDPBPtr paramBlock);
OSErr PBHGetVolAsync(WDPBPtr paramBlock);
OSErr PBCatMoveAsync(CMovePBPtr paramBlock);
OSErr PBDirCreateAsync(HParmBlkPtr paramBlock);
OSErr PBAllocContigAsync(ParmBlkPtr paramBlock);
OSErr PBHGetVInfoAsync(HParmBlkPtr paramBlock);
OSErr PBHOpenAsync(HParmBlkPtr paramBlock);
OSErr PBHOpenRFAsync(HParmBlkPtr paramBlock);
OSErr PBHOpenDFAsync(HParmBlkPtr paramBlock);
OSErr PBHCreateAsync(HParmBlkPtr paramBlock);
OSErr PBHDeleteAsync(HParmBlkPtr paramBlock);
OSErr PBHRenameAsync(HParmBlkPtr paramBlock);
OSErr PBHRstFLockAsync(HParmBlkPtr paramBlock);
OSErr PBHSetFLockAsync(HParmBlkPtr paramBlock);
OSErr PBHGetFInfoAsync(HParmBlkPtr paramBlock);
OSErr PBHSetFInfoAsync(HParmBlkPtr paramBlock);
OSErr PBMakeFSSpecAsync(HParmBlkPtr paramBlock);
OSErr PBHGetLogInInfoAsync(HParmBlkPtr paramBlock);
OSErr PBHMoveRenameAsync(HParmBlkPtr paramBlock);
OSErr PBExchangeFilesAsync(HParmBlkPtr paramBlock);
OSErr PBGetForeignPrivsAsync(HParmBlkPtr paramBlock);
OSErr PBSetForeignPrivsAsync(HParmBlkPtr paramBlock);
OSErr PBDTAddIconAsync(DTPBPtr paramBlock);
OSErr PBDTGetIconAsync(DTPBPtr paramBlock);
OSErr PBDTGetIconInfoAsync(DTPBPtr paramBlock);
OSErr PBDTAddAPPLAsync(DTPBPtr paramBlock);
OSErr PBDTRemoveAPPLAsync(DTPBPtr paramBlock);
OSErr PBDTGetAPPLAsync(DTPBPtr paramBlock);
OSErr PBDTSetCommentAsync(DTPBPtr paramBlock);
OSErr PBDTRemoveCommentAsync(DTPBPtr paramBlock);
OSErr PBDTGetCommentAsync(DTPBPtr paramBlock);
OSErr PBDTFlushAsync(DTPBPtr paramBlock);
OSErr PBDTResetAsync(DTPBPtr paramBlock);
OSErr PBDTGetInfoAsync(DTPBPtr paramBlock);
OSErr PBDTDeleteAsync(DTPBPtr paramBlock);
OSErr PBShareAsync(HParmBlkPtr paramBlock);
OSErr PBUnshareAsync(HParmBlkPtr paramBlock);
OSErr PBGetUGEntryAsync(HParmBlkPtr paramBlock);

// Calls on a parameter block; the Async form completes before it returns and leaves its result in ioResult.
OSErr PBReadSync(ParmBlkPtr paramBlock);
OSErr PBReadAsync(ParmBlkPtr paramBlock);
OSErr PBWriteSync(ParmBlkPtr paramBlock);
OSErr PBWriteAsync(ParmBlkPtr paramBlock);
OSErr PBGetEOFSync(ParmBlkPtr paramBlock);
OSErr PBGetEOFAsync(ParmBlkPtr paramBlock);
OSErr PBSetEOFSync(ParmBlkPtr paramBlock);
OSErr PBSetEOFAsync(ParmBlkPtr paramBlock);
OSErr PBGetFPosSync(ParmBlkPtr paramBlock);
OSErr PBGetFPosAsync(ParmBlkPtr paramBlock);
OSErr PBSetFPosSync(ParmBlkPtr paramBlock);
OSErr PBSetFPosAsync(ParmBlkPtr paramBlock);
OSErr PBFlushFileSync(ParmBlkPtr paramBlock);
OSErr PBFlushFileAsync(ParmBlkPtr paramBlock);
OSErr PBCloseSync(ParmBlkPtr paramBlock);
OSErr PBCloseAsync(ParmBlkPtr paramBlock);
OSErr PBAllocateSync(ParmBlkPtr paramBlock);
OSErr PBAllocContigSync(ParmBlkPtr paramBlock);
OSErr PBLockRangeSync(ParmBlkPtr paramBlock);
OSErr PBUnlockRangeSync(ParmBlkPtr paramBlock);
OSErr PBGetFCBInfoSync(FCBPBPtr paramBlock);
OSErr PBGetFCBInfoAsync(FCBPBPtr paramBlock);
OSErr PBGetVInfoSync(ParmBlkPtr paramBlock);
OSErr PBFlushVolSync(ParmBlkPtr paramBlock);
OSErr PBUnmountVol(ParmBlkPtr paramBlock);
OSErr PBVolumeMount(ParmBlkPtr paramBlock);
OSErr PBGetVolMountInfoSize(ParmBlkPtr paramBlock);
OSErr PBGetVolMountInfo(ParmBlkPtr paramBlock);

OSErr PBGetCatInfoSync(CInfoPBPtr paramBlock);
OSErr PBGetCatInfoAsync(CInfoPBPtr paramBlock);
OSErr PBSetCatInfoSync(CInfoPBPtr paramBlock);
OSErr PBSetCatInfoAsync(CInfoPBPtr paramBlock);
OSErr PBCatSearchSync(CSParamPtr paramBlock);
OSErr PBCatSearchAsync(CSParamPtr paramBlock);
OSErr PBXGetVolInfoSync(XVolumeParamPtr paramBlock);

OSErr PBHOpenSync(HParmBlkPtr paramBlock);
OSErr PBHOpenDFSync(HParmBlkPtr paramBlock);
OSErr PBHOpenRFSync(HParmBlkPtr paramBlock);
OSErr PBHOpenDenySync(HParmBlkPtr paramBlock);
OSErr PBHOpenRFDenySync(HParmBlkPtr paramBlock);
OSErr PBHCreateSync(HParmBlkPtr paramBlock);
OSErr PBHDeleteSync(HParmBlkPtr paramBlock);
OSErr PBHRenameSync(HParmBlkPtr paramBlock);
OSErr PBHRstFLockSync(HParmBlkPtr paramBlock);
OSErr PBHSetFLockSync(HParmBlkPtr paramBlock);
OSErr PBHGetFInfoSync(HParmBlkPtr paramBlock);
OSErr PBHSetFInfoSync(HParmBlkPtr paramBlock);
OSErr PBHGetVInfoSync(HParmBlkPtr paramBlock);
OSErr PBHMoveRenameSync(HParmBlkPtr paramBlock);
OSErr PBHCopyFileSync(HParmBlkPtr paramBlock);
OSErr PBExchangeFilesSync(HParmBlkPtr paramBlock);
OSErr PBDirCreateSync(HParmBlkPtr paramBlock);
OSErr PBCatMoveSync(CMovePBPtr paramBlock);
OSErr PBHGetVolSync(WDPBPtr paramBlock);
OSErr PBHSetVolSync(WDPBPtr paramBlock);
OSErr PBHGetDirAccessSync(HParmBlkPtr paramBlock);
OSErr PBHSetDirAccessSync(HParmBlkPtr paramBlock);
OSErr PBHGetLogInInfoSync(HParmBlkPtr paramBlock);
OSErr PBHMapIDSync(HParmBlkPtr paramBlock);
OSErr PBHMapNameSync(HParmBlkPtr paramBlock);
OSErr PBGetUGEntrySync(HParmBlkPtr paramBlock);
OSErr PBShareSync(HParmBlkPtr paramBlock);
OSErr PBUnshareSync(HParmBlkPtr paramBlock);
OSErr PBGetForeignPrivsSync(HParmBlkPtr paramBlock);
OSErr PBSetForeignPrivsSync(HParmBlkPtr paramBlock);
OSErr PBCreateFileIDRefSync(HParmBlkPtr paramBlock);
OSErr PBResolveFileIDRefSync(HParmBlkPtr paramBlock);
OSErr PBDeleteFileIDRefSync(HParmBlkPtr paramBlock);

OSErr PBDTGetPath(DTPBPtr paramBlock);
OSErr PBDTOpenInform(DTPBPtr paramBlock);
OSErr PBDTGetIconSync(DTPBPtr paramBlock);
OSErr PBDTGetIconInfoSync(DTPBPtr paramBlock);
OSErr PBDTGetAPPLSync(DTPBPtr paramBlock);
OSErr PBDTGetCommentSync(DTPBPtr paramBlock);
OSErr PBDTSetCommentSync(DTPBPtr paramBlock);
OSErr PBDTAddAPPLSync(DTPBPtr paramBlock);
OSErr PBDTAddIconSync(DTPBPtr paramBlock);
OSErr PBDTCloseDown(DTPBPtr paramBlock);
OSErr PBDTDeleteSync(DTPBPtr paramBlock);
OSErr PBDTFlushSync(DTPBPtr paramBlock);
OSErr PBDTGetInfoSync(DTPBPtr paramBlock);
OSErr PBDTRemoveAPPLSync(DTPBPtr paramBlock);
OSErr PBDTRemoveCommentSync(DTPBPtr paramBlock);
OSErr PBDTResetSync(DTPBPtr paramBlock);

// The calls with the arguments spelled out
OSErr HGetVol(StringPtr volName, FSVolumeRefNum* vRefNum, SInt32* dirID);
OSErr HSetVol(ConstStr63Param volName, FSVolumeRefNum vRefNum, SInt32 dirID);
OSErr FlushVol(ConstStr63Param volName, FSVolumeRefNum vRefNum);
OSErr UnmountVol(ConstStr63Param volName, FSVolumeRefNum vRefNum);
OSErr HOpen(FSVolumeRefNum vRefNum, SInt32 dirID, ConstStr255Param fileName, SInt8 permission, FSIORefNum* refNum);
OSErr HOpenDF(FSVolumeRefNum vRefNum, SInt32 dirID, ConstStr255Param fileName, SInt8 permission, FSIORefNum* refNum);
OSErr HOpenRF(FSVolumeRefNum vRefNum, SInt32 dirID, ConstStr255Param fileName, SInt8 permission, FSIORefNum* refNum);
OSErr HCreate(FSVolumeRefNum vRefNum, SInt32 dirID, ConstStr255Param fileName, OSType creator, OSType fileType);
OSErr DirCreate(FSVolumeRefNum vRefNum, SInt32 parentDirID, ConstStr255Param directoryName, SInt32* createdDirID);
OSErr HDelete(FSVolumeRefNum vRefNum, SInt32 dirID, ConstStr255Param fileName);
OSErr HGetFInfo(FSVolumeRefNum vRefNum, SInt32 dirID, ConstStr255Param fileName, FInfo* fndrInfo);
OSErr HSetFInfo(FSVolumeRefNum vRefNum, SInt32 dirID, ConstStr255Param fileName, const FInfo* fndrInfo);
OSErr HSetFLock(FSVolumeRefNum vRefNum, SInt32 dirID, ConstStr255Param fileName);
OSErr HRstFLock(FSVolumeRefNum vRefNum, SInt32 dirID, ConstStr255Param fileName);
OSErr HRename(FSVolumeRefNum vRefNum, SInt32 dirID, ConstStr255Param oldName, ConstStr255Param newName);
OSErr CatMove(FSVolumeRefNum vRefNum, SInt32 dirID, ConstStr255Param oldName, SInt32 newDirID, ConstStr255Param newName);
OSErr Allocate(FSIORefNum refNum, SInt32* count);
OSErr AllocContig(FSIORefNum refNum, SInt32* count);

OSErr FSpDirCreate(const FSSpec* spec, ScriptCode scriptTag, SInt32* createdDirID);
OSErr FSpSetFLock(const FSSpec* spec);
OSErr FSpRstFLock(const FSSpec* spec);
OSErr FSpRename(const FSSpec* spec, ConstStr255Param newName);
OSErr FSpCatMove(const FSSpec* source, const FSSpec* dest);
OSErr FSpExchangeFiles(const FSSpec* source, const FSSpec* dest);
#endif

// The calls on file system references that go with them
OSErr FSCreateDirectoryUnicode(const FSRef* parentRef, UniCharCount nameLength, const UniChar* name, FSCatalogInfoBitmap whichInfo, const FSCatalogInfo* catalogInfo, FSRef* newRef, FSSpecPtr newSpec, UInt32* newDirID);
OSErr FSMoveObject(const FSRef* ref, const FSRef* destDirectory, FSRef* newRef);
OSErr FSExchangeObjects(const FSRef* ref, const FSRef* destRef);
OSErr FSRenameUnicode(const FSRef* ref, UniCharCount nameLength, const UniChar* name, TextEncoding textEncodingHint, FSRef* newRef);
OSErr FSDeleteFork(const FSRef* ref, UniCharCount forkNameLength, const UniChar* forkName);
OSErr FSCreateFork(const FSRef* ref, UniCharCount forkNameLength, const UniChar* forkName);
OSErr FSIterateForks(const FSRef* ref, CatPositionRec* forkIterator, HFSUniStr255* forkName, SInt64* forkSize, UInt64* forkPhysicalSize);
OSErr FSFlushFork(FSIORefNum forkRefNum);

#pragma pack(push, 2)
typedef UInt8 FSForkInfoFlags;
struct FSForkInfo {
	FSForkInfoFlags flags;
	SInt8 permissions;
	FSVolumeRefNum volume;
	UInt32 reserved2;
	UInt32 nodeID;
	UInt32 forkID;
	UInt64 currentPosition;
	UInt64 logicalEOF;
	UInt64 physicalEOF;
	UInt64 process;
};
typedef struct FSForkInfo FSForkInfo;
typedef FSForkInfo* FSForkInfoPtr;
#pragma pack(pop)

OSErr FSGetForkCBInfo(FSIORefNum desiredRefNum, FSVolumeRefNum volume, short* iterator, FSIORefNum* actualRefNum, FSForkInfo* forkInfo, FSRef* ref, HFSUniStr255* outForkName);
// The volume of an open fork; fnOpnErr when the reference number is not open
OSErr GetVRefNum(FSIORefNum fileRefNum, FSVolumeRefNum* vRefNum);

OSErr PBCreateDirectoryUnicodeSync(FSRefParam* paramBlock);
OSErr PBDeleteObjectSync(FSRefParam* paramBlock);
OSErr PBMoveObjectSync(FSRefParam* paramBlock);
OSErr PBExchangeObjectsSync(FSRefParam* paramBlock);
OSErr PBRenameUnicodeSync(FSRefParam* paramBlock);
OSErr PBSetCatalogInfoSync(FSRefParam* paramBlock);

#if !__LP64__
#pragma pack(push, 2)
typedef struct FSRefForkIOParam {
	QElemPtr qLink;
	short qType, ioTrap;
	Ptr ioCmdAddr;
	IOCompletionUPP ioCompletion;
	volatile OSErr ioResult;
	const FSRef* parentRef;
	UniCharCount nameLength;
	const UniChar* name;
	FSCatalogInfoBitmap whichInfo;
	const FSCatalogInfo* catInfo;
	UniCharCount forkNameLength;
	const UniChar* forkName;
	SInt8 permissions;
	UInt8 reserved1;
	SInt16 forkRefNum;
	FSRef* newRef;
} FSRefForkIOParam, *FSRefForkIOParamPtr;

typedef struct FSForkCBInfoParam {
	QElemPtr qLink;
	short qType, ioTrap;
	Ptr ioCmdAddr;
	IOCompletionUPP ioCompletion;
	volatile OSErr ioResult;
	SInt16 desiredRefNum, volumeRefNum, iterator, actualRefNum;
	FSRef* ref;
	FSForkInfo* forkInfo;
	HFSUniStr255* forkName;
} FSForkCBInfoParam, *FSForkCBInfoParamPtr;

typedef struct FSRangeLockParam {
	QElemPtr qLink;
	short qType, ioTrap;
	Ptr ioCmdAddr;
	IOCompletionUPP ioCompletion;
	volatile OSErr ioResult;
	SInt16 forkRefNum;
	UInt64 requestCount;
	UInt16 positionMode;
	SInt64 positionOffset;
	UInt64 rangeStart;
} FSRangeLockParam, *FSRangeLockParamPtr;

typedef struct FSVolumeInfoParam {
	QElemPtr qLink;
	short qType, ioTrap;
	Ptr ioCmdAddr;
	IOCompletionUPP ioCompletion;
	volatile OSErr ioResult;
	StringPtr ioNamePtr;
	FSVolumeRefNum ioVRefNum;
	UInt32 volumeIndex;
	FSVolumeInfoBitmap whichInfo;
	FSVolumeInfo* volumeInfo;
	HFSUniStr255* volumeName;
	FSRef* ref;
} FSVolumeInfoParam, *FSVolumeInfoParamPtr;

typedef struct XCInfoPBRec {
	QElemPtr qLink;
	short qType, ioTrap;
	Ptr ioCmdAddr;
	ProcPtr ioCompletion;
	volatile OSErr ioResult;
	StringPtr ioNamePtr;
	short ioVRefNum;
	long filler1;
	StringPtr ioShortNamePtr;
	short filler2;
	short ioPDType;
	long ioPDAuxType;
	long filler3[2];
	long ioDirID;
} XCInfoPBRec, *XCInfoPBPtr;
#pragma pack(pop)
OSStatus PBCreateFileAndOpenForkUnicodeSync(FSRefForkIOParamPtr paramBlock);
void PBCreateFileAndOpenForkUnicodeAsync(FSRefForkIOParamPtr paramBlock);
OSErr PBGetForkCBInfoSync(FSForkCBInfoParam* paramBlock);
void PBGetForkCBInfoAsync(FSForkCBInfoParam* paramBlock);
OSStatus FSLockRange(SInt16 forkRefNum, UInt16 positionMode, SInt64 positionOffset, UInt64 requestCount, UInt64 *rangeStart);
OSStatus PBXLockRangeSync(FSRangeLockParamPtr paramBlock);
OSStatus PBXLockRangeAsync(FSRangeLockParamPtr paramBlock);
OSStatus FSUnlockRange(SInt16 forkRefNum, UInt16 positionMode, SInt64 positionOffset, UInt64 requestCount, UInt64 *rangeStart);
OSStatus PBXUnlockRangeSync(FSRangeLockParamPtr paramBlock);
OSStatus PBXUnlockRangeAsync(FSRangeLockParamPtr paramBlock);
OSErr PBGetVolumeInfoSync(FSVolumeInfoParam* paramBlock);
void PBGetVolumeInfoAsync(FSVolumeInfoParam* paramBlock);
OSErr FSSetVolumeInfo(FSVolumeRefNum volume, FSVolumeInfoBitmap whichInfo, const FSVolumeInfo *info);
OSErr PBSetVolumeInfoSync(FSVolumeInfoParam* paramBlock);
void PBSetVolumeInfoAsync(FSVolumeInfoParam* paramBlock);
OSErr PBSetVInfoSync(HParmBlkPtr paramBlock);
OSErr PBSetVInfoAsync(HParmBlkPtr paramBlock);
OSErr PBGetXCatInfoSync(XCInfoPBPtr paramBlock);
OSErr PBGetXCatInfoAsync(XCInfoPBPtr paramBlock);
#endif

OSErr PBCreateForkSync(FSForkIOParam* paramBlock);
OSErr PBDeleteForkSync(FSForkIOParam* paramBlock);
OSErr PBCompareFSRefsSync(FSRefParam* paramBlock);
Boolean FSIsFSRefValid(const FSRef* ref);
#if !__LP64__
OSStatus FSCreateFileAndOpenForkUnicode(const FSRef *parentRef, UniCharCount nameLength, const UniChar *name, FSCatalogInfoBitmap whichInfo, const FSCatalogInfo *catalogInfo, UniCharCount forkNameLength, const UniChar *forkName, SInt8 permissions, SInt16 *forkRefNum, FSRef *newRef);
#endif
void PBMakeFSRefUnicodeAsync(FSRefParam* paramBlock);
void PBCompareFSRefsAsync(FSRefParam* paramBlock);
void PBCreateFileUnicodeAsync(FSRefParam* paramBlock);
void PBCreateDirectoryUnicodeAsync(FSRefParam* paramBlock);
void PBDeleteObjectAsync(FSRefParam* paramBlock);
void PBMoveObjectAsync(FSRefParam* paramBlock);
void PBExchangeObjectsAsync(FSRefParam* paramBlock);
void PBRenameUnicodeAsync(FSRefParam* paramBlock);
void PBGetCatalogInfoAsync(FSRefParam* paramBlock);
void PBSetCatalogInfoAsync(FSRefParam* paramBlock);
void PBCreateForkAsync(FSForkIOParam* paramBlock);
void PBDeleteForkAsync(FSForkIOParam* paramBlock);
#if !__LP64__
void PBMakeFSRefAsync(FSRefParam* paramBlock);
#endif


// ---- The HFS interfaces of the File Manager (32-bit only) -------------------------------------------------
// Parameter blocks of the calls that name items by volume, directory ID and name. The layout, field by
// field, is the one the public interface has: applications fill these in place.

typedef OSType FNMessage;

enum {
	kFNDirectoryModifiedMessage = 1
};

typedef struct OpaqueFNSubscriptionRef* FNSubscriptionRef;
typedef void (*FNSubscriptionProcPtr)(FNMessage message, OptionBits flags, void* refcon, FNSubscriptionRef subscription);
typedef FNSubscriptionProcPtr FNSubscriptionUPP;

enum {
	kFNNoImplicitAllSubscription = (1 << 0),
	kFNNotifyInBackground = (1 << 1)
};

OSStatus FNNotify(const FSRef* ref, FNMessage message, OptionBits flags);
OSStatus FNNotifyByPath(const UInt8* path, FNMessage message, OptionBits flags);
OSStatus FNNotifyAll(FNMessage message, OptionBits flags);
OSStatus FNSubscribe(const FSRef* directoryRef, FNSubscriptionUPP callback, void* refcon, OptionBits flags, FNSubscriptionRef* subscription);
OSStatus FNSubscribeByPath(const UInt8* directoryPath, FNSubscriptionUPP callback, void* refcon, OptionBits flags, FNSubscriptionRef* subscription);
OSStatus FNUnsubscribe(FNSubscriptionRef subscription);
OSStatus FNGetDirectoryForSubscription(FNSubscriptionRef subscription, FSRef* ref);
FNSubscriptionUPP NewFNSubscriptionUPP(FNSubscriptionProcPtr userRoutine);
void DisposeFNSubscriptionUPP(FNSubscriptionUPP userUPP);
void InvokeFNSubscriptionUPP(FNMessage message, OptionBits flags, void* refcon, FNSubscriptionRef subscription, FNSubscriptionUPP userUPP);




#ifdef __cplusplus
}
#endif

#endif
