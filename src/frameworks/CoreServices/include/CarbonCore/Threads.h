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

#ifndef _CARBONCORE_THREADS_H_
#define _CARBONCORE_THREADS_H_

#include "MacTypes.h"

#ifdef __cplusplus
extern "C" {
#endif

// The Thread Manager: cooperative threads that run one at a time and switch only when they ask to.

typedef UInt16 ThreadState;
enum {
	kReadyThreadState = 0,
	kStoppedThreadState = 1,
	kRunningThreadState = 2
};

typedef void* ThreadTaskRef;

typedef UInt32 ThreadStyle;
enum {
	kCooperativeThread = 1L << 0,
	kPreemptiveThread = 1L << 1
};

typedef UInt32 ThreadID;
enum {
	kNoThreadID = 0,
	kCurrentThreadID = 1,
	kApplicationThreadID = 2
};

typedef UInt32 ThreadOptions;
enum {
	kNewSuspend = (1 << 0),
	kUsePremadeThread = (1 << 1),
	kCreateIfNeeded = (1 << 2),
	kFPUNotNeeded = (1 << 3),
	kExactMatchThread = (1 << 4)
};

struct SchedulerInfoRec {
	UInt32 InfoRecSize;
	ThreadID CurrentThreadID;
	ThreadID SuggestedThreadID;
	ThreadID InterruptedCoopThreadID;
};
typedef struct SchedulerInfoRec SchedulerInfoRec;
typedef SchedulerInfoRec* SchedulerInfoRecPtr;

typedef void* voidPtr;

typedef voidPtr (*ThreadEntryProcPtr)(void* threadParam);
typedef ThreadID (*ThreadSchedulerProcPtr)(SchedulerInfoRecPtr schedulerInfo);
typedef void (*ThreadSwitchProcPtr)(ThreadID threadBeingSwitched, void* switchProcParam);
typedef void (*ThreadTerminationProcPtr)(ThreadID threadTerminated, void* terminationProcParam);
typedef void (*DebuggerNewThreadProcPtr)(ThreadID threadCreated);
typedef void (*DebuggerDisposeThreadProcPtr)(ThreadID threadDeleted);
typedef ThreadID (*DebuggerThreadSchedulerProcPtr)(SchedulerInfoRecPtr schedulerInfo);

typedef ThreadEntryProcPtr ThreadEntryUPP;
typedef ThreadSchedulerProcPtr ThreadSchedulerUPP;
typedef ThreadSwitchProcPtr ThreadSwitchUPP;
typedef ThreadTerminationProcPtr ThreadTerminationUPP;
typedef DebuggerNewThreadProcPtr DebuggerNewThreadUPP;
typedef DebuggerDisposeThreadProcPtr DebuggerDisposeThreadUPP;
typedef DebuggerThreadSchedulerProcPtr DebuggerThreadSchedulerUPP;

typedef ThreadEntryUPP ThreadEntryTPP;
typedef ThreadSchedulerUPP ThreadSchedulerTPP;
typedef ThreadSwitchUPP ThreadSwitchTPP;
typedef ThreadTerminationUPP ThreadTerminationTPP;
typedef DebuggerNewThreadUPP DebuggerNewThreadTPP;
typedef DebuggerDisposeThreadUPP DebuggerDisposeThreadTPP;
typedef DebuggerThreadSchedulerUPP DebuggerThreadSchedulerTPP;

#if !defined(CARBONCORE_EXPORT_UPP_FUNCTIONS)
#ifdef __cplusplus
inline ThreadEntryUPP NewThreadEntryUPP(ThreadEntryProcPtr p) { return p; }
inline ThreadSchedulerUPP NewThreadSchedulerUPP(ThreadSchedulerProcPtr p) { return p; }
inline ThreadSwitchUPP NewThreadSwitchUPP(ThreadSwitchProcPtr p) { return p; }
inline ThreadTerminationUPP NewThreadTerminationUPP(ThreadTerminationProcPtr p) { return p; }
inline DebuggerNewThreadUPP NewDebuggerNewThreadUPP(DebuggerNewThreadProcPtr p) { return p; }
inline DebuggerDisposeThreadUPP NewDebuggerDisposeThreadUPP(DebuggerDisposeThreadProcPtr p) { return p; }
inline DebuggerThreadSchedulerUPP NewDebuggerThreadSchedulerUPP(DebuggerThreadSchedulerProcPtr p) { return p; }
inline void DisposeThreadEntryUPP(ThreadEntryUPP) { }
inline void DisposeThreadSchedulerUPP(ThreadSchedulerUPP) { }
inline void DisposeThreadSwitchUPP(ThreadSwitchUPP) { }
inline void DisposeThreadTerminationUPP(ThreadTerminationUPP) { }
inline void DisposeDebuggerNewThreadUPP(DebuggerNewThreadUPP) { }
inline void DisposeDebuggerDisposeThreadUPP(DebuggerDisposeThreadUPP) { }
inline void DisposeDebuggerThreadSchedulerUPP(DebuggerThreadSchedulerUPP) { }
inline voidPtr InvokeThreadEntryUPP(void* threadParam, ThreadEntryUPP u) { return (*u)(threadParam); }
inline ThreadID InvokeThreadSchedulerUPP(SchedulerInfoRecPtr i, ThreadSchedulerUPP u) { return (*u)(i); }
inline void InvokeThreadSwitchUPP(ThreadID t, void* p, ThreadSwitchUPP u) { (*u)(t, p); }
inline void InvokeThreadTerminationUPP(ThreadID t, void* p, ThreadTerminationUPP u) { (*u)(t, p); }
inline void InvokeDebuggerNewThreadUPP(ThreadID t, DebuggerNewThreadUPP u) { (*u)(t); }
inline void InvokeDebuggerDisposeThreadUPP(ThreadID t, DebuggerDisposeThreadUPP u) { (*u)(t); }
inline ThreadID InvokeDebuggerThreadSchedulerUPP(SchedulerInfoRecPtr i, DebuggerThreadSchedulerUPP u) { return (*u)(i); }
#else
#define NewThreadEntryUPP(p) ((ThreadEntryUPP) (p))
#define NewThreadSchedulerUPP(p) ((ThreadSchedulerUPP) (p))
#define NewThreadSwitchUPP(p) ((ThreadSwitchUPP) (p))
#define NewThreadTerminationUPP(p) ((ThreadTerminationUPP) (p))
#define NewDebuggerNewThreadUPP(p) ((DebuggerNewThreadUPP) (p))
#define NewDebuggerDisposeThreadUPP(p) ((DebuggerDisposeThreadUPP) (p))
#define NewDebuggerThreadSchedulerUPP(p) ((DebuggerThreadSchedulerUPP) (p))
#define DisposeThreadEntryUPP(u)
#define DisposeThreadSchedulerUPP(u)
#define DisposeThreadSwitchUPP(u)
#define DisposeThreadTerminationUPP(u)
#define DisposeDebuggerNewThreadUPP(u)
#define DisposeDebuggerDisposeThreadUPP(u)
#define DisposeDebuggerThreadSchedulerUPP(u)
#define InvokeThreadEntryUPP(p, u) ((*(u))(p))
#define InvokeThreadSchedulerUPP(i, u) ((*(u))(i))
#define InvokeThreadSwitchUPP(t, p, u) ((*(u))(t, p))
#define InvokeThreadTerminationUPP(t, p, u) ((*(u))(t, p))
#define InvokeDebuggerNewThreadUPP(t, u) ((*(u))(t))
#define InvokeDebuggerDisposeThreadUPP(t, u) ((*(u))(t))
#define InvokeDebuggerThreadSchedulerUPP(i, u) ((*(u))(i))
#endif
#endif

OSErr NewThread(ThreadStyle threadStyle, ThreadEntryTPP threadEntry, void* threadParam, Size stackSize,
	ThreadOptions options, void** threadResult, ThreadID* threadMade);
OSErr SetThreadScheduler(ThreadSchedulerTPP threadScheduler);
OSErr SetThreadSwitcher(ThreadID thread, ThreadSwitchTPP threadSwitcher, void* switchProcParam, Boolean inOrOut);
OSErr SetThreadTerminator(ThreadID thread, ThreadTerminationTPP threadTerminator, void* terminationProcParam);
OSErr SetDebuggerNotificationProcs(DebuggerNewThreadTPP notifyNewThread, DebuggerDisposeThreadTPP notifyDisposeThread,
	DebuggerThreadSchedulerTPP notifyThreadScheduler);
OSErr CreateThreadPool(ThreadStyle threadStyle, SInt16 numToCreate, Size stackSize);
OSErr GetFreeThreadCount(ThreadStyle threadStyle, SInt16* freeCount);
OSErr GetSpecificFreeThreadCount(ThreadStyle threadStyle, Size stackSize, SInt16* freeCount);
OSErr GetDefaultThreadStackSize(ThreadStyle threadStyle, Size* stackSize);
OSErr ThreadCurrentStackSpace(ThreadID thread, UInt32* freeStack);
OSErr DisposeThread(ThreadID threadToDump, void* threadResult, Boolean recycleThread);
OSErr YieldToThread(ThreadID suggestedThread);
OSErr YieldToAnyThread(void);
OSErr GetCurrentThread(ThreadID* currentThreadID);
OSErr GetThreadState(ThreadID threadToGet, ThreadState* threadState);
OSErr SetThreadState(ThreadID threadToSet, ThreadState newState, ThreadID suggestedThread);
OSErr SetThreadStateEndCritical(ThreadID threadToSet, ThreadState newState, ThreadID suggestedThread);
OSErr ThreadBeginCritical(void);
OSErr ThreadEndCritical(void);
OSErr GetThreadCurrentTaskRef(ThreadTaskRef* threadTRef);
OSErr GetThreadStateGivenTaskRef(ThreadTaskRef threadTRef, ThreadID threadToGet, ThreadState* threadState);
OSErr SetThreadReadyGivenTaskRef(ThreadTaskRef threadTRef, ThreadID threadToSet);

#ifdef __cplusplus
}
#endif

#endif
