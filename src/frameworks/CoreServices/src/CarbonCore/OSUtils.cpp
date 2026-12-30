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

#define CARBONCORE_EXPORT_UPP_FUNCTIONS
#include <errno.h>
#include <time.h>
#include <CarbonCore/OSUtils.h>
#include <CarbonCore/MacErrors.h>
#include <CarbonCore/MixedModeCallable.h>
#include <CarbonCore/Timer.h>
#include <stdint.h>
#include <pthread.h>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <libkern/OSCacheControl.h>
#include <pwd.h>
#include <unistd.h>
#include <string.h>
#include <limits.h>

CFStringRef CSCopyUserName(Boolean useShortName)
{
	struct passwd pwd, *result = nullptr;
	char buffer[4096];

	if (getpwuid_r(geteuid(), &pwd, buffer, sizeof(buffer), &result) != 0 || !result)
		return nullptr;
	// The full name is the first field of the comment
	if (!useShortName && result->pw_gecos && result->pw_gecos[0])
	{
		const char* comma = strchr(result->pw_gecos, ',');
		CFIndex length = comma ? (CFIndex) (comma - result->pw_gecos) : (CFIndex) strlen(result->pw_gecos);
		return CFStringCreateWithBytes(nullptr, (const UInt8*) result->pw_gecos, length, kCFStringEncodingUTF8, false);
	}
	return CFStringCreateWithCString(nullptr, result->pw_name, kCFStringEncodingUTF8);
}

CFStringRef CSCopyMachineName(void)
{
	char name[256];

	if (gethostname(name, sizeof(name)) != 0)
		return nullptr;
	name[sizeof(name) - 1] = 0;
	return CFStringCreateWithCString(nullptr, name, kCFStringEncodingUTF8);
}

// The ticks (1/60 s) since the system started, counted from the same uptime clock as Microseconds. The result
// wraps around like the 32-bit value it is.
UInt32 TickCount(void)
{
	UnsignedWide uptime;
	Microseconds(&uptime);
	return (UInt32) (*reinterpret_cast<uint64_t*>(&uptime) * 60 / 1000000);
}

void Delay(unsigned long numTicks, unsigned long* finalTicks)
{
	// the ticks are 1/60 s: the sleep is a multiple of the exact fraction, not of a rounded tick
	struct timespec wait;
	wait.tv_sec = (time_t) (numTicks / 60);
	wait.tv_nsec = (long) ((numTicks % 60) * 1000000000ull / 60);
	while (nanosleep(&wait, &wait) == -1 && errno == EINTR)
		;
	if (finalTicks)
		*finalTicks = TickCount();
}

// ---- The Deferred Task Manager ----------------------------------------------------------------------

namespace
{

struct DeferredTaskQueue
{
	std::mutex lock;
	std::condition_variable cv;
	std::deque<DeferredTask*> tasks;
	bool started = false;
};

DeferredTaskQueue& deferredQueue()
{
	static auto* q = new DeferredTaskQueue;
	return *q;
}

void* deferredTaskThread(void*)
{
	DeferredTaskQueue& q = deferredQueue();
	std::unique_lock<std::mutex> lk(q.lock);
	while (true)
	{
		if (q.tasks.empty())
		{
			q.cv.wait(lk);
			continue;
		}
		DeferredTask* task = q.tasks.front();
		q.tasks.pop_front();
		// a program's UPP: converted at the call (MixedModeCallable.h)
		DeferredTaskUPP routine = task->dtAddr;
		long param = task->dtParam;
		// The task is out of the queue before it runs: it may install itself again
		task->qType = 0;
		lk.unlock();
		if (routine)
			(*_MixedModeCallableProc(routine))(param);
		lk.lock();
	}
	return nullptr;
}

}

OSErr DTInstall(DeferredTaskPtr dtTaskPtr)
{
	if (!dtTaskPtr)
		return paramErr;
	DeferredTaskQueue& q = deferredQueue();
	std::lock_guard<std::mutex> lk(q.lock);
	dtTaskPtr->qType = dtQType;
	q.tasks.push_back(dtTaskPtr);
	if (!q.started)
	{
		q.started = true;
		pthread_t t;
		pthread_attr_t attr;
		pthread_attr_init(&attr);
		pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
		pthread_create(&t, &attr, deferredTaskThread, nullptr);
		pthread_attr_destroy(&attr);
	}
	q.cv.notify_one();
	return noErr;
}

// Takes a task out of the queue if it has not run yet
OSErr DTUninstall(DeferredTaskPtr dtTaskPtr)
{
	if (!dtTaskPtr)
		return paramErr;
	DeferredTaskQueue& q = deferredQueue();
	std::lock_guard<std::mutex> lk(q.lock);
	for (auto it = q.tasks.begin(); it != q.tasks.end(); ++it)
	{
		if (*it == dtTaskPtr)
		{
			q.tasks.erase(it);
			dtTaskPtr->qType = 0;
			return noErr;
		}
	}
	return noErr;
}

extern "C" DeferredTaskUPP NewDeferredTaskUPP(DeferredTaskProcPtr userRoutine)
{
	return userRoutine;
}

extern "C" void DisposeDeferredTaskUPP(DeferredTaskUPP userUPP)
{
	(void) userUPP;
}

extern "C" void InvokeDeferredTaskUPP(long dtParam, DeferredTaskUPP userUPP)
{
	(*_MixedModeCallableProc(userUPP))(dtParam);
}

// The queues are changed under one lock, so that elements can be added and taken out from any thread (the classic calls did it
// with interrupts disabled)
static std::mutex& queueLock()
{
	static std::mutex lock;
	return lock;
}

extern "C" void Enqueue(QElemPtr qElement, QHdrPtr qHeader)
{
	if (!qElement || !qHeader)
		return;
	std::lock_guard<std::mutex> lk(queueLock());
	QElem* element = (QElem*) qElement;
	element->qLink = nullptr;
	if (qHeader->qTail)
		qHeader->qTail->qLink = element;
	else
		qHeader->qHead = element;
	qHeader->qTail = element;
}

extern "C" OSErr Dequeue(QElemPtr qElement, QHdrPtr qHeader)
{
	if (!qElement || !qHeader)
		return qErr;
	std::lock_guard<std::mutex> lk(queueLock());
	QElem* previous = nullptr;
	for (QElem* e = qHeader->qHead; e; previous = e, e = e->qLink)
	{
		if (e != qElement)
			continue;
		if (previous)
			previous->qLink = e->qLink;
		else
			qHeader->qHead = e->qLink;
		if (qHeader->qTail == e)
			qHeader->qTail = previous;
		e->qLink = nullptr;
		return noErr;
	}
	return qErr;
}

#if !__LP64__
static std::mutex locationLock;
static MachineLocation storedLocation;
static bool hasStoredLocation = false;

void WriteLocation(const MachineLocation* loc)
{
	if (loc)
	{
		// There is no parameter RAM: the location is kept in the process.
		std::lock_guard<std::mutex> guard(locationLock);
		storedLocation = *loc;
		hasStoredLocation = true;
	}
}

// Mac OS X 10.14.4 returns NULL (measured, i386). This follows the documentation of the Mac OS X 10.4 era, where programs read
// the system's copy of parameter RAM: there is none, so it is a record with the valid marker and empty settings.
SysPPtr GetSysPPtr(void)
{
	static SysParmType parameters = {0xa8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
	return &parameters;
}
#endif

// Until the caller supplies a location, report only the offset of the current time zone.
void ReadLocation(MachineLocation* loc)
{
	if (!loc)
		return;
#if !__LP64__
	{
		std::lock_guard<std::mutex> guard(locationLock);
		if (hasStoredLocation)
		{
			*loc = storedLocation;
			return;
		}
	}
#endif
	time_t now = time(nullptr);
	struct tm local;
	localtime_r(&now, &local);
	uint32_t delta = (uint32_t) local.tm_gmtoff & 0x00FFFFFFu;
	if (local.tm_isdst > 0)
		delta |= 0x80000000u;
	loc->latitude = 0;
	loc->longitude = 0;
	loc->u.gmtDelta = (int32_t) delta;
}

#if !__LP64__
void MakeDataExecutable(void* baseAddress, unsigned long length)
{
	// Not __builtin___clear_cache: GCC emits nothing for it on PowerPC Darwin
	if (baseAddress && length)
		sys_icache_invalidate(baseAddress, length);
}

// Darling has no parameter RAM to write or initialize.
OSErr WriteParam(void) { return prWrErr; }
OSErr InitUtil(void) { return prInitErr; }

// The Start Manager keeps the default video device in parameter RAM, which Darling does not have: the choice lives for the process,
// and starts as "no default video device" (sdSlot 0, so that the first video device that is there is the one that is used).
static DefVideoRec g_defaultVideo = { 0, 0 };

void GetVideoDefault(DefVideoPtr paramBlock)
{
	if (paramBlock)
		*paramBlock = g_defaultVideo;
}

void SetVideoDefault(DefVideoPtr paramBlock)
{
	if (paramBlock)
		g_defaultVideo = *paramBlock;
}

// The A5 register of a 68K program holds the address of its global variables. Native code has no such register: there is nothing
// to set, and the value before is 0 (Mojave 10.14.4 i386 gives 0 from both, also after SetA5 of another value).
long SetCurrentA5(void)
{
	return 0;
}

long SetA5(long newA5)
{
	(void) newA5;
	return 0;
}
#endif
