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
#include <CarbonCore/Threads.h>
#include <CarbonCore/MacErrors.h>
#include <CarbonCore/MixedModeCallable.h>
#include <pthread.h>
#include <stdint.h>
#include <algorithm>
#include <condition_variable>
#include <deque>
#include <map>
#include <mutex>

// The Thread Manager. Every cooperative thread is an operating system thread of its own, but only the thread that
// holds the baton runs: a thread gives the baton away only inside YieldToThread, YieldToAnyThread, SetThreadState
// (when it changes its own state), and when it ends. The application's main thread is the "application thread" and
// is part of the rotation like every other thread.

extern "C" {
voidPtr InvokeThreadEntryUPP(void* threadParam, ThreadEntryUPP userUPP);
ThreadID InvokeThreadSchedulerUPP(SchedulerInfoRecPtr schedulerInfo, ThreadSchedulerUPP userUPP);
void InvokeThreadSwitchUPP(ThreadID threadBeingSwitched, void* switchProcParam, ThreadSwitchUPP userUPP);
void InvokeThreadTerminationUPP(ThreadID threadTerminated, void* terminationProcParam, ThreadTerminationUPP userUPP);
void InvokeDebuggerNewThreadUPP(ThreadID threadCreated, DebuggerNewThreadUPP userUPP);
void InvokeDebuggerDisposeThreadUPP(ThreadID threadDeleted, DebuggerDisposeThreadUPP userUPP);
}

namespace
{

const Size kDefaultStackSize = 512 * 1024;

struct TMThread
{
	ThreadID id = 0;
	bool application = false; // the thread of the application (main)
	bool external = false; // some other operating system thread: not part of the cooperative rotation
	ThreadState state = kReadyThreadState;
	ThreadEntryTPP entry = nullptr;
	void* param = nullptr;
	void** result = nullptr;
	Size stackSize = 0;
	bool started = false;
	bool finished = false;
	bool disposed = false;
	int critical = 0;
	ThreadSwitchTPP inProc = nullptr;
	void* inParam = nullptr;
	ThreadSwitchTPP outProc = nullptr;
	void* outParam = nullptr;
	ThreadTerminationTPP terminator = nullptr;
	void* terminatorParam = nullptr;
	const char* stackBase = nullptr; // the highest address of the stack
	size_t stackBytes = 0;
};

std::mutex g_lock;
std::condition_variable g_cv;
std::map<ThreadID, TMThread*> g_threads;
std::deque<TMThread*> g_ready; // ready threads in the order they get the baton
TMThread* g_running = nullptr; // holds the baton
TMThread* g_app = nullptr;
ThreadID g_nextID = 0x100;
ThreadSchedulerTPP g_scheduler = nullptr;
DebuggerNewThreadTPP g_notifyNew = nullptr;
DebuggerDisposeThreadTPP g_notifyDispose = nullptr;
thread_local TMThread* t_self = nullptr;
int g_taskRefToken;

// Finds or makes the record of the calling operating system thread. Called with the lock held.
TMThread* selfLocked()
{
	if (t_self)
		return t_self;
	TMThread* t = new TMThread;
	t->id = g_nextID;
	g_nextID += 0x10;
	t->started = true; // it is running already
	t->stackBase = static_cast<const char*>(pthread_get_stackaddr_np(pthread_self()));
	t->stackBytes = pthread_get_stacksize_np(pthread_self());
	if (!g_app && pthread_main_np())
	{
		t->application = true;
		t->state = kRunningThreadState;
		g_app = t;
		g_running = t;
	}
	else
	{
		t->external = true;
		t->state = kRunningThreadState;
	}
	g_threads[t->id] = t;
	t_self = t;
	return t;
}

TMThread* lookupLocked(ThreadID id, TMThread* self)
{
	if (id == kNoThreadID)
		return nullptr;
	if (id == kCurrentThreadID)
		return self;
	if (id == kApplicationThreadID)
		return g_app;
	auto it = g_threads.find(id);
	if (it == g_threads.end() || it->second->finished || it->second->disposed)
		return nullptr;
	return it->second;
}

void removeReadyLocked(TMThread* t)
{
	g_ready.erase(std::remove(g_ready.begin(), g_ready.end(), t), g_ready.end());
}

bool isReadyLocked(TMThread* t)
{
	return std::find(g_ready.begin(), g_ready.end(), t) != g_ready.end();
}

// Chooses the thread that gets the baton: the one the scheduler names, else the suggested one, else the thread that
// has waited longest. Returns nullptr when no other thread is ready. The lock is released around the scheduler call.
TMThread* pickNext(std::unique_lock<std::mutex>& l, TMThread* self, ThreadID suggested)
{
	TMThread* pick = nullptr;
	ThreadSchedulerTPP scheduler = g_scheduler;
	if (scheduler)
	{
		SchedulerInfoRec info = { sizeof(SchedulerInfoRec), self->id, suggested, 0 };
		l.unlock();
		ThreadID chosen = InvokeThreadSchedulerUPP(&info, scheduler);
		l.lock();
		if (chosen != kNoThreadID)
		{
			auto it = g_threads.find(chosen);
			if (it != g_threads.end() && isReadyLocked(it->second))
				pick = it->second;
		}
	}
	if (!pick && suggested != kNoThreadID)
	{
		auto it = g_threads.find(suggested == kApplicationThreadID && g_app ? g_app->id : suggested);
		if (it != g_threads.end() && isReadyLocked(it->second))
			pick = it->second;
	}
	if (!pick)
	{
		for (TMThread* t : g_ready)
		{
			if (!t->external)
			{
				pick = t;
				break;
			}
		}
	}
	return pick;
}

void* threadMain(void* arg);

// Gives the baton to next and waits until the calling thread has it back. The caller has put itself in the ready
// queue (or not) already.
void handOver(std::unique_lock<std::mutex>& l, TMThread* self, TMThread* next)
{
	removeReadyLocked(next);
	if (self->outProc)
	{
		ThreadSwitchTPP p = self->outProc;
		void* pp = self->outParam;
		l.unlock();
		InvokeThreadSwitchUPP(self->id, pp, p);
		l.lock();
	}
	g_running = next;
	next->state = kRunningThreadState;
	if (!next->started)
	{
		next->started = true;
		pthread_attr_t attr;
		pthread_attr_init(&attr);
		pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
		pthread_attr_setstacksize(&attr, next->stackSize);
		pthread_t pt;
		pthread_create(&pt, &attr, threadMain, next);
		pthread_attr_destroy(&attr);
	}
	g_cv.notify_all();
	g_cv.wait(l, [&] { return g_running == self || self->disposed; });
	if (self->disposed)
	{
		l.unlock();
		delete self;
		pthread_exit(nullptr);
	}
	if (self->inProc)
	{
		ThreadSwitchTPP p = self->inProc;
		void* pp = self->inParam;
		l.unlock();
		InvokeThreadSwitchUPP(self->id, pp, p);
		l.lock();
	}
}

void* threadMain(void* arg)
{
	TMThread* self = static_cast<TMThread*>(arg);
	std::unique_lock<std::mutex> l(g_lock);
	t_self = self;
	self->stackBase = static_cast<const char*>(pthread_get_stackaddr_np(pthread_self()));
	self->stackBytes = pthread_get_stacksize_np(pthread_self());
	g_cv.wait(l, [&] { return g_running == self || self->disposed; });
	if (self->disposed)
	{
		l.unlock();
		delete self;
		return nullptr;
	}
	if (self->inProc)
	{
		ThreadSwitchTPP p = self->inProc;
		void* pp = self->inParam;
		l.unlock();
		InvokeThreadSwitchUPP(self->id, pp, p);
		l.lock();
	}
	ThreadEntryTPP entry = self->entry;
	void* param = self->param;
	l.unlock();
	void* r = InvokeThreadEntryUPP(param, entry);
	l.lock();

	if (self->result)
		*self->result = r;
	if (self->terminator)
	{
		ThreadTerminationTPP p = self->terminator;
		void* pp = self->terminatorParam;
		self->terminator = nullptr; // a terminator that disposes its own thread must not run again
		l.unlock();
		InvokeThreadTerminationUPP(self->id, pp, p);
		l.lock();
	}
	self->finished = true;
	g_threads.erase(self->id);
	TMThread* next = nullptr;
	for (TMThread* t : g_ready)
	{
		if (!t->external)
		{
			next = t;
			break;
		}
	}
	if (!next)
		next = g_app; // everything else is stopped: wake the application thread
	if (next)
	{
		removeReadyLocked(next);
		g_running = next;
		next->state = kRunningThreadState;
	}
	g_cv.notify_all();
	l.unlock();
	delete self;
	return nullptr;
}

OSErr switchAway(std::unique_lock<std::mutex>& l, TMThread* self, ThreadID suggested)
{
	if (self->external)
		return noErr;
	if (self->critical > 0)
		return threadProtocolErr;
	TMThread* next = pickNext(l, self, suggested);
	if (!next)
		return noErr;
	self->state = kReadyThreadState;
	g_ready.push_back(self);
	handOver(l, self, next);
	return noErr;
}

}

OSErr NewThread(ThreadStyle threadStyle, ThreadEntryTPP threadEntry, void* threadParam, Size stackSize,
	ThreadOptions options, void** threadResult, ThreadID* threadMade)
{
	// QUIRK: only cooperative threads exist; any style with the preemptive bit is paramErr, a style of 0 makes a
	// cooperative thread. Evidence: black-box observation on macOS 10.14.4 (tier 2).
	// Test: thread_manager_new_thread_errors
	if ((threadStyle & ~kCooperativeThread) != 0 || !threadEntry || !threadMade)
		return paramErr;
	std::unique_lock<std::mutex> l(g_lock);
	selfLocked();
	TMThread* t = new TMThread;
	t->id = g_nextID;
	g_nextID += 0x10;
	t->entry = threadEntry;
	t->param = threadParam;
	t->result = threadResult;
	t->stackSize = std::max<Size>(stackSize > 0 ? stackSize : kDefaultStackSize, 128 * 1024);
	t->state = (options & kNewSuspend) ? kStoppedThreadState : kReadyThreadState;
	g_threads[t->id] = t;
	if (t->state == kReadyThreadState)
		g_ready.push_back(t);
	ThreadID id = t->id;
	*threadMade = id;
	DebuggerNewThreadTPP notify = g_notifyNew;
	l.unlock();
	if (notify)
		InvokeDebuggerNewThreadUPP(id, notify);
	return noErr;
}

OSErr SetThreadScheduler(ThreadSchedulerTPP threadScheduler)
{
	std::lock_guard<std::mutex> l(g_lock);
	g_scheduler = threadScheduler;
	return noErr;
}

OSErr SetThreadSwitcher(ThreadID thread, ThreadSwitchTPP threadSwitcher, void* switchProcParam, Boolean inOrOut)
{
	std::lock_guard<std::mutex> l(g_lock);
	TMThread* t = lookupLocked(thread, selfLocked());
	if (!t)
		return threadNotFoundErr;
	if (inOrOut)
	{
		t->inProc = threadSwitcher;
		t->inParam = switchProcParam;
	}
	else
	{
		t->outProc = threadSwitcher;
		t->outParam = switchProcParam;
	}
	return noErr;
}

OSErr SetThreadTerminator(ThreadID thread, ThreadTerminationTPP threadTerminator, void* terminationProcParam)
{
	std::lock_guard<std::mutex> l(g_lock);
	TMThread* t = lookupLocked(thread, selfLocked());
	if (!t)
		return threadNotFoundErr;
	t->terminator = threadTerminator;
	t->terminatorParam = terminationProcParam;
	return noErr;
}

OSErr SetDebuggerNotificationProcs(DebuggerNewThreadTPP notifyNewThread, DebuggerDisposeThreadTPP notifyDisposeThread,
	DebuggerThreadSchedulerTPP notifyThreadScheduler)
{
	(void) notifyThreadScheduler;
	std::lock_guard<std::mutex> l(g_lock);
	g_notifyNew = notifyNewThread;
	g_notifyDispose = notifyDisposeThread;
	return noErr;
}

OSErr CreateThreadPool(ThreadStyle threadStyle, SInt16 numToCreate, Size stackSize)
{
	// Threads are made when they are needed: there is no pool to fill.
	(void) threadStyle; (void) numToCreate; (void) stackSize;
	return noErr;
}

OSErr GetFreeThreadCount(ThreadStyle threadStyle, SInt16* freeCount)
{
	// QUIRK: the pool calls (deprecated since 10.3) report paramErr and a zero count, also after CreateThreadPool.
	// Evidence: black-box observation on macOS 10.14.4 (tier 2). Test: thread_manager_pool_counts
	(void) threadStyle;
	if (freeCount)
		*freeCount = 0;
	return paramErr;
}

OSErr GetSpecificFreeThreadCount(ThreadStyle threadStyle, Size stackSize, SInt16* freeCount)
{
	// QUIRK: see GetFreeThreadCount.
	(void) threadStyle; (void) stackSize;
	if (freeCount)
		*freeCount = 0;
	return paramErr;
}

OSErr GetDefaultThreadStackSize(ThreadStyle threadStyle, Size* stackSize)
{
	(void) threadStyle;
	if (!stackSize)
		return paramErr;
	*stackSize = kDefaultStackSize;
	return noErr;
}

OSErr ThreadCurrentStackSpace(ThreadID thread, UInt32* freeStack)
{
	if (!freeStack)
		return paramErr;
	std::lock_guard<std::mutex> l(g_lock);
	TMThread* self = selfLocked();
	TMThread* t = lookupLocked(thread, self);
	if (!t)
		return threadNotFoundErr;
	size_t space = t->stackBytes;
	if (t == self && t->stackBase)
	{
		// the stack grows down from its base; what is left is the distance from the stack pointer to the far end
		const char* sp = reinterpret_cast<const char*>(__builtin_frame_address(0));
		size_t used = static_cast<size_t>(t->stackBase - sp);
		space = used < t->stackBytes ? t->stackBytes - used : 0;
	}
	*freeStack = static_cast<UInt32>(std::min<size_t>(space, UINT32_MAX));
	return noErr;
}

OSErr DisposeThread(ThreadID threadToDump, void* threadResult, Boolean recycleThread)
{
	(void) recycleThread;
	std::unique_lock<std::mutex> l(g_lock);
	TMThread* self = selfLocked();
	TMThread* t = lookupLocked(threadToDump, self);
	if (!t)
		return threadNotFoundErr;
	if (t->application || t->external)
		return threadProtocolErr;
	if (t->result)
		*t->result = threadResult;
	DebuggerDisposeThreadTPP notify = g_notifyDispose;
	ThreadID id = t->id;
	// The termination procedure runs once, here: a disposed thread that wakes later only deletes its record.
	ThreadTerminationTPP terminator = t->terminator;
	void* terminatorParam = t->terminatorParam;
	t->terminator = nullptr;
	removeReadyLocked(t);
	g_threads.erase(t->id);
	if (t == self)
	{
		// a thread that disposes itself ends here; the baton stays with it until the procedure has returned
		if (terminator)
		{
			l.unlock();
			InvokeThreadTerminationUPP(id, terminatorParam, terminator);
			l.lock();
		}
		t->finished = true;
		TMThread* next = nullptr;
		for (TMThread* r : g_ready)
		{
			if (!r->external)
			{
				next = r;
				break;
			}
		}
		if (!next)
			next = g_app;
		if (next)
		{
			removeReadyLocked(next);
			g_running = next;
			next->state = kRunningThreadState;
		}
		g_cv.notify_all();
		l.unlock();
		if (notify)
			InvokeDebuggerDisposeThreadUPP(id, notify);
		delete t;
		pthread_exit(nullptr);
	}
	t->disposed = true;
	bool started = t->started;
	g_cv.notify_all();
	l.unlock();
	if (terminator)
		InvokeThreadTerminationUPP(id, terminatorParam, terminator);
	if (!started)
		delete t; // no operating system thread was made yet
	// a started thread deletes its own record when it wakes and sees it was disposed
	if (notify)
		InvokeDebuggerDisposeThreadUPP(id, notify);
	return noErr;
}

OSErr YieldToThread(ThreadID suggestedThread)
{
	std::unique_lock<std::mutex> l(g_lock);
	TMThread* self = selfLocked();
	TMThread* target = lookupLocked(suggestedThread, self);
	if (!target)
		return threadNotFoundErr;
	if (target == self || target->state == kStoppedThreadState)
		return noErr;
	return switchAway(l, self, target->id);
}

OSErr YieldToAnyThread(void)
{
	std::unique_lock<std::mutex> l(g_lock);
	TMThread* self = selfLocked();
	return switchAway(l, self, kNoThreadID);
}

OSErr GetCurrentThread(ThreadID* currentThreadID)
{
	if (!currentThreadID)
		return paramErr;
	std::lock_guard<std::mutex> l(g_lock);
	*currentThreadID = selfLocked()->id;
	return noErr;
}

#if !__LP64__
OSErr MacGetCurrentThread(ThreadID* currentThreadID) { return GetCurrentThread(currentThreadID); }
#endif

OSErr GetThreadState(ThreadID threadToGet, ThreadState* threadState)
{
	if (!threadState)
		return paramErr;
	std::lock_guard<std::mutex> l(g_lock);
	TMThread* t = lookupLocked(threadToGet, selfLocked());
	if (!t)
		return threadNotFoundErr;
	*threadState = t->state;
	return noErr;
}

static OSErr setThreadStateLocked(std::unique_lock<std::mutex>& l, ThreadID threadToSet, ThreadState newState,
	ThreadID suggestedThread)
{
	TMThread* self = selfLocked();
	TMThread* t = lookupLocked(threadToSet, self);
	if (!t)
		return threadNotFoundErr;
	if (newState != kReadyThreadState && newState != kStoppedThreadState)
		return paramErr;
	if (t == self)
	{
		if (newState == kReadyThreadState)
			return switchAway(l, self, suggestedThread);
		// stopping the running thread: another thread has to run
		if (self->external || self->critical > 0)
			return threadProtocolErr;
		TMThread* next = pickNext(l, self, suggestedThread);
		if (!next)
			return threadProtocolErr; // nobody is left to run, the thread would never wake
		self->state = kStoppedThreadState;
		handOver(l, self, next);
		return noErr;
	}
	if (newState == kReadyThreadState && t->state == kStoppedThreadState)
	{
		t->state = kReadyThreadState;
		g_ready.push_back(t);
	}
	else if (newState == kStoppedThreadState && t->state == kReadyThreadState)
	{
		removeReadyLocked(t);
		t->state = kStoppedThreadState;
	}
	return noErr;
}

OSErr SetThreadState(ThreadID threadToSet, ThreadState newState, ThreadID suggestedThread)
{
	std::unique_lock<std::mutex> l(g_lock);
	return setThreadStateLocked(l, threadToSet, newState, suggestedThread);
}

OSErr SetThreadStateEndCritical(ThreadID threadToSet, ThreadState newState, ThreadID suggestedThread)
{
	std::unique_lock<std::mutex> l(g_lock);
	TMThread* self = selfLocked();
	if (self->critical == 0)
		return threadProtocolErr;
	self->critical--;
	return setThreadStateLocked(l, threadToSet, newState, suggestedThread);
}

OSErr ThreadBeginCritical(void)
{
	std::lock_guard<std::mutex> l(g_lock);
	selfLocked()->critical++;
	return noErr;
}

OSErr ThreadEndCritical(void)
{
	std::lock_guard<std::mutex> l(g_lock);
	TMThread* self = selfLocked();
	// QUIRK: ending a critical section that was not begun is threadProtocolErr; sections nest.
	// Evidence: black-box observation on macOS 10.14.4 (tier 2). Test: thread_manager_critical_sections
	if (self->critical == 0)
		return threadProtocolErr;
	self->critical--;
	return noErr;
}

OSErr GetThreadCurrentTaskRef(ThreadTaskRef* threadTRef)
{
	if (!threadTRef)
		return paramErr;
	// All the cooperative threads of the application belong to one task.
	*threadTRef = &g_taskRefToken;
	return noErr;
}

OSErr GetThreadStateGivenTaskRef(ThreadTaskRef threadTRef, ThreadID threadToGet, ThreadState* threadState)
{
	if (threadTRef != &g_taskRefToken || !threadState)
		return paramErr;
	std::lock_guard<std::mutex> l(g_lock);
	TMThread* self = selfLocked();
	TMThread* t = lookupLocked(threadToGet, self);
	if (!t)
		return threadNotFoundErr;
	*threadState = t->state;
	return noErr;
}

OSErr SetThreadReadyGivenTaskRef(ThreadTaskRef threadTRef, ThreadID threadToSet)
{
	if (threadTRef != &g_taskRefToken)
		return paramErr;
	std::lock_guard<std::mutex> l(g_lock);
	TMThread* t = lookupLocked(threadToSet, selfLocked());
	if (!t)
		return threadNotFoundErr;
	if (t->state == kStoppedThreadState)
	{
		t->state = kReadyThreadState;
		g_ready.push_back(t);
	}
	return noErr;
}

// Applications built for the old interface import the UPP calls as functions.
extern "C" ThreadEntryUPP NewThreadEntryUPP(ThreadEntryProcPtr p) { return p; }
extern "C" ThreadSchedulerUPP NewThreadSchedulerUPP(ThreadSchedulerProcPtr p) { return p; }
extern "C" ThreadSwitchUPP NewThreadSwitchUPP(ThreadSwitchProcPtr p) { return p; }
extern "C" ThreadTerminationUPP NewThreadTerminationUPP(ThreadTerminationProcPtr p) { return p; }
extern "C" DebuggerNewThreadUPP NewDebuggerNewThreadUPP(DebuggerNewThreadProcPtr p) { return p; }
extern "C" DebuggerDisposeThreadUPP NewDebuggerDisposeThreadUPP(DebuggerDisposeThreadProcPtr p) { return p; }
extern "C" DebuggerThreadSchedulerUPP NewDebuggerThreadSchedulerUPP(DebuggerThreadSchedulerProcPtr p) { return p; }
extern "C" void DisposeThreadEntryUPP(ThreadEntryUPP) { }
extern "C" void DisposeThreadSchedulerUPP(ThreadSchedulerUPP) { }
extern "C" void DisposeThreadSwitchUPP(ThreadSwitchUPP) { }
extern "C" void DisposeThreadTerminationUPP(ThreadTerminationUPP) { }
extern "C" void DisposeDebuggerNewThreadUPP(DebuggerNewThreadUPP) { }
extern "C" void DisposeDebuggerDisposeThreadUPP(DebuggerDisposeThreadUPP) { }
extern "C" void DisposeDebuggerThreadSchedulerUPP(DebuggerThreadSchedulerUPP) { }
// The routines are a program's UPPs: a PowerPC program's is a transition vector, so each is converted before the call
// (MixedModeCallable.h). The internal calls above go through these functions.
extern "C" voidPtr InvokeThreadEntryUPP(void* threadParam, ThreadEntryUPP u) { return (*_MixedModeCallableProc(u))(threadParam); }
extern "C" ThreadID InvokeThreadSchedulerUPP(SchedulerInfoRecPtr i, ThreadSchedulerUPP u) { return (*_MixedModeCallableProc(u))(i); }
extern "C" void InvokeThreadSwitchUPP(ThreadID t, void* p, ThreadSwitchUPP u) { (*_MixedModeCallableProc(u))(t, p); }
extern "C" void InvokeThreadTerminationUPP(ThreadID t, void* p, ThreadTerminationUPP u) { (*_MixedModeCallableProc(u))(t, p); }
extern "C" void InvokeDebuggerNewThreadUPP(ThreadID t, DebuggerNewThreadUPP u) { (*_MixedModeCallableProc(u))(t); }
extern "C" void InvokeDebuggerDisposeThreadUPP(ThreadID t, DebuggerDisposeThreadUPP u) { (*_MixedModeCallableProc(u))(t); }
extern "C" ThreadID InvokeDebuggerThreadSchedulerUPP(SchedulerInfoRecPtr i, DebuggerThreadSchedulerUPP u) { return (*_MixedModeCallableProc(u))(i); }
