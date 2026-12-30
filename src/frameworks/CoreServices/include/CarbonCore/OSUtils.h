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

#ifndef _CS_OSUTILS_H
#define _CS_OSUTILS_H
#include <CoreServices/MacTypes.h>
#include <CoreFoundation/CFString.h>

#ifdef __cplusplus
extern "C" {
#endif

// The name of the logged in user: the account's short name, or its full name
CFStringRef CSCopyUserName(Boolean useShortName);
// The name the computer goes by on the network
CFStringRef CSCopyMachineName(void);

// Time since system startup in ticks of 1/60 second.
UInt32 TickCount(void);

// Waits for numTicks ticks (1/60 s); *finalTicks, if given, is TickCount() when the call returns.
void Delay(unsigned long numTicks, unsigned long* finalTicks);

// The Deferred Task Manager: a task runs once, soon after it is installed, on a thread of its own.
typedef void (*DeferredTaskProcPtr)(long dtParam);
typedef DeferredTaskProcPtr DeferredTaskUPP;

#pragma pack(push, 2)
struct DeferredTask {
	void* volatile qLink;
	short qType;
	volatile short dtFlags;
	DeferredTaskUPP dtAddr;
	long dtParam;
	long dtReserved;
};
typedef struct DeferredTask DeferredTask;
typedef DeferredTask* DeferredTaskPtr;
#pragma pack(pop)

enum {
	dtQType = 7
};

// Operating-system queues (Inside Macintosh: Operating System Utilities): an element starts with the link and the type
#pragma pack(push, 2)
struct QElem {
	struct QElem* qLink;
	short qType;
	short qData[1];
};
typedef struct QElem QElem;
// (QElemPtr is an untyped pointer here, as in the other headers of CarbonCore that use it; the header holds QElem pointers)
typedef void* QElemPtr;
struct QHdr {
	volatile short qFlags;
	QElem* volatile qHead;
	QElem* volatile qTail;
};
typedef struct QHdr QHdr;
typedef QHdr* QHdrPtr;

// Where the machine is: the latitude and longitude (fractions of 90 degrees) and the offset from GMT in seconds east, a
// signed 24-bit number in the low three bytes of gmtDelta, with the high byte (dlsDelta) negative while daylight saving
// time is in effect
struct MachineLocation {
	Fract latitude;
	Fract longitude;
	union {
#if TARGET_RT_BIG_ENDIAN
		SInt8 dlsDelta;
#endif
#if __LP64__
		int gmtDelta;
#else
		long gmtDelta;
#endif
		struct {
#if TARGET_RT_LITTLE_ENDIAN
			SInt8 pad[3];
#endif
			SInt8 Delta;
		} dls;
	} u;
};
typedef struct MachineLocation MachineLocation;
#pragma pack(pop)

#if !__LP64__
OSErr DTInstall(DeferredTaskPtr dtTaskPtr);
OSErr DTUninstall(DeferredTaskPtr dtTaskPtr);
#endif
// Enqueue adds an element at the end of a queue; Dequeue takes it out, or returns qErr if it is not in the queue
// (also in 64-bit code: the macOS CarbonCore exports both there)
void Enqueue(QElemPtr qElement, QHdrPtr qHeader);
OSErr Dequeue(QElemPtr qElement, QHdrPtr qHeader);
void ReadLocation(MachineLocation* loc);
#if !__LP64__
void WriteLocation(const MachineLocation* loc);
#pragma pack(push, 2)
typedef struct SysParmType {
	UInt8 valid, aTalkA, aTalkB, config;
	short portA, portB;
	long alarm;
	short font, kbdPrint, volClik, misc;
} SysParmType, *SysPPtr;
#pragma pack(pop)
SysPPtr GetSysPPtr(void);
void MakeDataExecutable(void* baseAddress, unsigned long length);
OSErr WriteParam(void);
OSErr InitUtil(void);

// The default video device parameter block of the Start Manager (Inside Macintosh: Operating System Utilities, Start Manager)
struct DefVideoRec
{
	SInt8 sdSlot;
	SInt8 sdSResource;
};
typedef struct DefVideoRec DefVideoRec;
typedef DefVideoRec* DefVideoPtr;
void GetVideoDefault(DefVideoPtr paramBlock);
void SetVideoDefault(DefVideoPtr paramBlock);
long SetCurrentA5(void);
long SetA5(long newA5);
#endif

#if !defined(CARBONCORE_EXPORT_UPP_FUNCTIONS)
#ifdef __cplusplus
inline DeferredTaskUPP NewDeferredTaskUPP(DeferredTaskProcPtr userRoutine) { return userRoutine; }
inline void DisposeDeferredTaskUPP(DeferredTaskUPP) { }
#else
#define NewDeferredTaskUPP(userRoutine) ((DeferredTaskUPP) userRoutine)
#define DisposeDeferredTaskUPP(userUPP)
#endif
// Exported by CarbonCore: a program's UPP is converted before the call (MixedModeCallable.h)
void InvokeDeferredTaskUPP(long dtParam, DeferredTaskUPP userUPP);
#endif

#ifdef __cplusplus
}
#endif

#endif
