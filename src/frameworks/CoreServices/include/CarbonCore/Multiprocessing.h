/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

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

#ifndef MULTIPROCESSING_H
#define MULTIPROCESSING_H
#include "MacTypes.h"

#ifdef __cplusplus
extern "C" {
#endif


#define MPLibraryName "MPLibrary"
#define MP_API_Version "2.3"

enum {
	MPLibrary_MajorVersion = 2,
	MPLibrary_MinorVersion = 3,
	MPLibrary_Release = 1,
	MPLibrary_DevelopmentRevision = 1
};

typedef struct OpaqueMPProcessID* MPProcessID;
typedef struct OpaqueMPTaskID* MPTaskID;
typedef struct OpaqueMPQueueID* MPQueueID;
typedef struct OpaqueMPSemaphoreID* MPSemaphoreID;
typedef struct OpaqueMPCriticalRegionID* MPCriticalRegionID;
typedef struct OpaqueMPTimerID* MPTimerID;
typedef struct OpaqueMPEventID* MPEventID;
typedef struct OpaqueMPAddressSpaceID* MPAddressSpaceID;
typedef struct OpaqueMPNotificationID* MPNotificationID;
typedef struct OpaqueMPCoherenceID* MPCoherenceID;
typedef struct OpaqueMPCpuID* MPCpuID;
typedef struct OpaqueMPAreaID* MPAreaID;
typedef struct OpaqueMPConsoleID* MPConsoleID;
typedef struct OpaqueMPOpaqueID* MPOpaqueID;

enum {
	kOpaqueAnyID = 0,
	kOpaqueProcessID = 1,
	kOpaqueTaskID = 2,
	kOpaqueTimerID = 3,
	kOpaqueQueueID = 4,
	kOpaqueSemaphoreID = 5,
	kOpaqueCriticalRegionID = 6,
	kOpaqueCpuID = 7,
	kOpaqueAddressSpaceID = 8,
	kOpaqueEventID = 9,
	kOpaqueCoherenceID = 10,
	kOpaqueAreaID = 11,
	kOpaqueNotificationID = 12,
	kOpaqueConsoleID = 13
};
typedef UInt32 MPOpaqueIDClass;

enum {
	kMPNoID = 0
};

typedef OptionBits MPTaskOptions;
typedef ItemCount TaskStorageIndex;
typedef LogicalAddress TaskStorageValue;
typedef ItemCount MPSemaphoreCount;
typedef UInt32 MPTaskWeight;
typedef UInt32 MPEventFlags;
typedef UInt32 MPExceptionKind;
typedef UInt32 MPTaskStateKind;
typedef UInt32 MPPageSizeClass;

enum {
	kDurationImmediate = 0,
	kDurationForever = 0x7FFFFFFF,
	kDurationMillisecond = 1,
	kDurationMicrosecond = -1
};

ItemCount MPProcessors(void);
ItemCount MPProcessorsScheduled(void);

enum {
	kMPCreateTaskSuspendedMask = 1L << 0,
	kMPCreateTaskTakesAllExceptionsMask = 1L << 1,
	kMPCreateTaskNotDebuggableMask = 1L << 2,
	kMPCreateTaskValidOptionsMask = kMPCreateTaskSuspendedMask | kMPCreateTaskTakesAllExceptionsMask | kMPCreateTaskNotDebuggableMask
};

typedef OSStatus (*TaskProc)(void* parameter);

OSStatus MPCreateTask(TaskProc entryPoint, void* parameter, ByteCount stackSize, MPQueueID notifyQueue,
	void* terminationParameter1, void* terminationParameter2, MPTaskOptions options, MPTaskID* task);
OSStatus MPTerminateTask(MPTaskID task, OSStatus terminationStatus);
OSStatus MPSetTaskWeight(MPTaskID task, MPTaskWeight weight);
Boolean MPTaskIsPreemptive(MPTaskID taskID);
void MPExit(OSStatus status);
void MPYield(void);
MPTaskID MPCurrentTaskID(void);
OSStatus MPSetTaskType(MPTaskID task, OSType taskType);

OSStatus MPAllocateTaskStorageIndex(TaskStorageIndex* taskIndex);
OSStatus MPDeallocateTaskStorageIndex(TaskStorageIndex taskIndex);
OSStatus MPSetTaskStorageValue(TaskStorageIndex taskIndex, TaskStorageValue value);
TaskStorageValue MPGetTaskStorageValue(TaskStorageIndex taskIndex);

OSStatus MPCreateQueue(MPQueueID* queue);
OSStatus MPDeleteQueue(MPQueueID queue);
OSStatus MPNotifyQueue(MPQueueID queue, void* param1, void* param2, void* param3);
OSStatus MPWaitOnQueue(MPQueueID queue, void** param1, void** param2, void** param3, Duration timeout);
OSStatus MPSetQueueReserve(MPQueueID queue, ItemCount count);

OSStatus MPCreateSemaphore(MPSemaphoreCount maximumValue, MPSemaphoreCount initialValue, MPSemaphoreID* semaphore);
OSStatus MPDeleteSemaphore(MPSemaphoreID semaphore);
OSStatus MPSignalSemaphore(MPSemaphoreID semaphore);
OSStatus MPWaitOnSemaphore(MPSemaphoreID semaphore, Duration timeout);

#define MPCreateBinarySemaphore(semaphore) MPCreateSemaphore(1, 1, (semaphore))

OSStatus MPCreateCriticalRegion(MPCriticalRegionID* criticalRegion);
OSStatus MPDeleteCriticalRegion(MPCriticalRegionID criticalRegion);
OSStatus MPEnterCriticalRegion(MPCriticalRegionID criticalRegion, Duration timeout);
OSStatus MPExitCriticalRegion(MPCriticalRegionID criticalRegion);

OSStatus MPCreateEvent(MPEventID* event);
OSStatus MPDeleteEvent(MPEventID event);
OSStatus MPSetEvent(MPEventID event, MPEventFlags flags);
OSStatus MPWaitForEvent(MPEventID event, MPEventFlags* flags, Duration timeout);

OSStatus MPCreateNotification(MPNotificationID* notificationID);
OSStatus MPDeleteNotification(MPNotificationID notificationID);
OSStatus MPModifyNotification(MPNotificationID notificationID, MPOpaqueID anID, void* notifyParam1, void* notifyParam2, void* notifyParam3);
OSStatus MPModifyNotificationParameters(MPNotificationID notificationID, MPOpaqueIDClass kind, void* notifyParam1, void* notifyParam2, void* notifyParam3);
OSStatus MPCauseNotification(MPNotificationID notificationID);

enum {
	kMPPreserveTimerIDMask = 1L << 0,
	kMPTimeIsDeltaMask = 1L << 1,
	kMPTimeIsDurationMask = 1L << 2
};

OSStatus MPDelayUntil(AbsoluteTime* expirationTime);
OSStatus MPCreateTimer(MPTimerID* timerID);
OSStatus MPDeleteTimer(MPTimerID timerID);
OSStatus MPSetTimerNotify(MPTimerID timerID, MPOpaqueID anID, void* notifyParam1, void* notifyParam2, void* notifyParam3);
OSStatus MPArmTimer(MPTimerID timerID, AbsoluteTime* expirationTime, OptionBits options);
OSStatus MPCancelTimer(MPTimerID timerID, AbsoluteTime* timeRemaining);

enum {
	kMPMaxAllocSize = 1024L * 1024 * 1024
};

enum {
	kMPAllocateDefaultAligned = 0,
	kMPAllocate8ByteAligned = 3,
	kMPAllocate16ByteAligned = 4,
	kMPAllocate32ByteAligned = 5,
	kMPAllocate1024ByteAligned = 10,
	kMPAllocate4096ByteAligned = 12,
	kMPAllocateMaxAlignment = 16,
	kMPAllocateAltiVecAligned = kMPAllocate16ByteAligned,
	kMPAllocateVMXAligned = kMPAllocateAltiVecAligned,
	kMPAllocateVMPageAligned = 254,
	kMPAllocateInterlockAligned = 255
};

enum {
	kMPAllocateClearMask = 0x0001,
	kMPAllocateGloballyMask = 0x0002,
	kMPAllocateResidentMask = 0x0004,
	kMPAllocateNoGrowthMask = 0x0010,
	kMPAllocateNoCreateMask = 0x0020
};

LogicalAddress MPAllocateAligned(ByteCount size, UInt8 alignment, OptionBits options);
LogicalAddress MPAllocate(ByteCount size);
void MPFree(LogicalAddress object);
ByteCount MPGetAllocatedBlockSize(LogicalAddress object);
void MPBlockCopy(LogicalAddress source, LogicalAddress destination, ByteCount size);
void MPBlockClear(LogicalAddress address, ByteCount size);

#if !__LP64__
enum {
	kMPTaskStateRegisters = 0, kMPTaskStateFPU = 1, kMPTaskStateVectors = 2,
	kMPTaskStateMachine = 3, kMPTaskState32BitMemoryException = 4, kMPTaskStateTaskInfo = 5
};
enum {
	kMPTaskPropagate = 0, kMPTaskResumeStep = 1, kMPTaskResumeBranch = 2,
	kMPTaskResumeMask = 0, kMPTaskPropagateMask = 1 << kMPTaskPropagate,
	kMPTaskResumeStepMask = 1 << kMPTaskResumeStep, kMPTaskResumeBranchMask = 1 << kMPTaskResumeBranch
};
enum { kMPTaskBlocked = 0, kMPTaskReady = 1, kMPTaskRunning = 2, kMPTaskInfoVersion = 3 };

#pragma pack(push, 4)
typedef struct MPTaskInfoVersion2 {
	PBVersion version;
	OSType name, queueName;
	UInt16 runState, lastCPU;
	UInt32 weight;
	MPProcessID processID;
	AbsoluteTime cpuTime, schedTime, creationTime;
	ItemCount codePageFaults, dataPageFaults, preemptions;
	MPCpuID cpuID;
} MPTaskInfoVersion2;

typedef struct MPTaskInfo {
	PBVersion version;
	OSType name, queueName;
	UInt16 runState, lastCPU;
	UInt32 weight;
	MPProcessID processID;
	AbsoluteTime cpuTime, schedTime, creationTime;
	ItemCount codePageFaults, dataPageFaults, preemptions;
	MPCpuID cpuID;
	MPOpaqueID blockedObject;
	MPAddressSpaceID spaceID;
	LogicalAddress stackBase, stackLimit, stackCurr;
} MPTaskInfo;
#pragma pack(pop)

typedef UInt32 MPDebuggerLevel;
enum {
	kMPLowLevelDebugger = 0x00000000,
	kMPMidLevelDebugger = 0x10000000,
	kMPHighLevelDebugger = 0x20000000
};

OSStatus MPSetExceptionHandler(MPTaskID task, MPQueueID exceptionQ);
OSStatus MPDisposeTaskException(MPTaskID task, OptionBits action);
OSStatus MPExtractTaskState(MPTaskID task, MPTaskStateKind kind, void* info);
OSStatus MPSetTaskState(MPTaskID task, MPTaskStateKind kind, void* info);
OSStatus MPThrowException(MPTaskID task, MPExceptionKind kind);
OSStatus MPRegisterDebugger(MPQueueID queue, MPDebuggerLevel level);
OSStatus MPUnregisterDebugger(MPQueueID queue);
#endif

typedef void* (*MPRemoteProcedure)(void* parameter);
typedef UInt8 MPRemoteContext;
enum {
	kMPAnyRemoteContext = 0,
	kMPOwningProcessRemoteContext = 1,
	kMPInterruptRemoteContext = 2,
	kMPAsyncInterruptRemoteContext = 3
};

void* MPRemoteCall(MPRemoteProcedure remoteProc, void* parameter, MPRemoteContext context);
#if !__LP64__
void MPDataToCode(LogicalAddress address, ByteCount size);
void* MPRemoteCallCFM(MPRemoteProcedure remoteProc, void* parameter, MPRemoteContext context);
#endif
Boolean _MPIsFullyInitialized(void);
void _MPLibraryVersion(const char** versionCString, UInt32* major, UInt32* minor, UInt32* release, UInt32* revision);
Boolean _MPLibraryIsCompatible(const char* versionCString, UInt32 major, UInt32 minor, UInt32 release, UInt32 revision);

#define MPLibraryIsLoaded() (true)


#ifdef __cplusplus
}
#endif

#endif
