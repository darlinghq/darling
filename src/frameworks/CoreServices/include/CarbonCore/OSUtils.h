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

#if !__LP64__
OSErr DTInstall(DeferredTaskPtr dtTaskPtr);
OSErr DTUninstall(DeferredTaskPtr dtTaskPtr);
#endif

#if !defined(CARBONCORE_EXPORT_UPP_FUNCTIONS)
#ifdef __cplusplus
inline DeferredTaskUPP NewDeferredTaskUPP(DeferredTaskProcPtr userRoutine) { return userRoutine; }
inline void DisposeDeferredTaskUPP(DeferredTaskUPP) { }
inline void InvokeDeferredTaskUPP(long dtParam, DeferredTaskUPP userUPP) { (*userUPP)(dtParam); }
#else
#define NewDeferredTaskUPP(userRoutine) ((DeferredTaskUPP) userRoutine)
#define DisposeDeferredTaskUPP(userUPP)
#define InvokeDeferredTaskUPP(dtParam, userUPP) (*userUPP)(dtParam)
#endif
#endif

#ifdef __cplusplus
}
#endif

#endif
