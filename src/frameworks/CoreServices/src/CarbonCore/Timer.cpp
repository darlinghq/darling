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
#include <CarbonCore/Timer.h>
#include <CarbonCore/MacErrors.h>
#include <CarbonCore/MixedModeCallable.h>
#include <mach/mach_time.h>
#include <pthread.h>
#include <stdint.h>
#include <chrono>
#include <condition_variable>
#include <map>
#include <mutex>

extern "C" void InvokeTimerUPP(TMTaskPtr tmTaskPtr, TimerUPP userUPP);

// The microseconds since the system started. The uptime counter is in units of the time base, which are converted
// to nanoseconds first.
void Microseconds(UnsignedWide* tickCount)
{
	static mach_timebase_info_data_t timebase;
	static std::once_flag once;
	std::call_once(once, [] { mach_timebase_info(&timebase); });

	uint64_t nanoseconds = mach_absolute_time();
	if (timebase.numer != timebase.denom)
		nanoseconds = nanoseconds / timebase.denom * timebase.numer + nanoseconds % timebase.denom * timebase.numer / timebase.denom;
	*reinterpret_cast<uint64_t*>(tickCount) = nanoseconds / 1000;
}

// The Time Manager: a task is a TMTask the application owns. Priming it makes a service thread call
// its routine once the time has passed; the thread runs the routine, not the thread that primed it.
// Reference: Inside Macintosh: Processes (Time Manager), and Timer.h.

namespace
{

const short kTMXTaskMask = 0x4000; // set by InsXTime: an extended task

struct TimeManager
{
	std::mutex lock;
	std::condition_variable cv;
	// Active tasks by deadline in nanoseconds on the monotonic clock
	std::multimap<uint64_t, TMTask*> active;
	bool started = false;
};

TimeManager& manager()
{
	static auto* m = new TimeManager;
	return *m;
}

uint64_t nowNanoseconds()
{
	return (uint64_t) std::chrono::duration_cast<std::chrono::nanoseconds>(
		std::chrono::steady_clock::now().time_since_epoch()).count();
}

// positive: milliseconds, negative: microseconds
int64_t countToNanoseconds(long count)
{
	return count >= 0 ? (int64_t) count * 1000000 : -(int64_t) count * 1000;
}

std::multimap<uint64_t, TMTask*>::iterator findTask(TimeManager& m, TMTask* task)
{
	for (auto it = m.active.begin(); it != m.active.end(); ++it)
		if (it->second == task)
			return it;
	return m.active.end();
}

void* serviceThread(void*)
{
	TimeManager& m = manager();
	std::unique_lock<std::mutex> lk(m.lock);
	while (true)
	{
		if (m.active.empty())
		{
			m.cv.wait(lk);
			continue;
		}
		auto first = m.active.begin();
		uint64_t now = nowNanoseconds();
		if (first->first > now)
		{
			m.cv.wait_for(lk, std::chrono::nanoseconds(first->first - now));
			continue;
		}
		TMTask* task = first->second;
		m.active.erase(first);
		task->qType &= ~kTMTaskActive;
		TimerUPP routine = task->tmAddr;
		lk.unlock();
		if (routine)
			InvokeTimerUPP(task, routine);
		lk.lock();
	}
	return nullptr;
}

void startService(TimeManager& m)
{
	if (m.started)
		return;
	m.started = true;
	pthread_t t;
	pthread_attr_t attr;
	pthread_attr_init(&attr);
	pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
	pthread_create(&t, &attr, serviceThread, nullptr);
	pthread_attr_destroy(&attr);
}

} // namespace

void InsTime(QElemPtr tmTaskPtr)
{
	// Installing only makes the task known: it runs once it is primed
	(void) tmTaskPtr;
}

void InsXTime(QElemPtr tmTaskPtr)
{
	if (!tmTaskPtr)
		return;
	static_cast<TMTask*>(tmTaskPtr)->qType |= kTMXTaskMask;
}

// QUIRK: priming a task that is active already changes nothing: the first count stays in force. Priming
// a task that was never installed works. A count of 0 runs the routine at once.
// A task is active when the Time Manager holds it waiting, not when its qType has the kTMTaskActive bit: the program
// owns the record and does not have to clear qType before InsTime (the fields it does not set hold whatever its
// memory had), so a stale bit must not keep the task from running.
// Not documented. Evidence: black-box observation on macOS 10.14.4 i386 (tier 2),
// vd-upstream/mac-probes/rl1202-timemgr-probe.c.
// Test: tests/src/time_manager.c (time_manager_quirk_prime_active_task_is_ignored)
void PrimeTime(QElemPtr tmTaskPtr, long count)
{
	TMTask* task = static_cast<TMTask*>(tmTaskPtr);
	if (!task)
		return;
	TimeManager& m = manager();
	std::lock_guard<std::mutex> lk(m.lock);
	if (findTask(m, task) != m.active.end())
		return;
	task->tmCount = count;
	task->qType |= kTMTaskActive;
	m.active.insert({nowNanoseconds() + countToNanoseconds(count), task});
	startService(m);
	m.cv.notify_all();
}

// QUIRK: removing a task that is still waiting leaves the time that remained in tmCount as a negative
// number of microseconds. Not documented. Evidence: black-box observation on macOS 10.14.4 i386 (tier 2).
// Test: tests/src/time_manager.c (time_manager_quirk_remove_leaves_remaining_time)
void RmvTime(QElemPtr tmTaskPtr)
{
	TMTask* task = static_cast<TMTask*>(tmTaskPtr);
	if (!task)
		return;
	TimeManager& m = manager();
	std::lock_guard<std::mutex> lk(m.lock);
	auto it = findTask(m, task);
	if (it == m.active.end())
		return;
	uint64_t now = nowNanoseconds();
	uint64_t remaining = it->first > now ? it->first - now : 0;
	m.active.erase(it);
	task->qType &= ~kTMTaskActive;
	task->tmCount = -(long) (remaining / 1000);
}

OSErr InstallTimeTask(QElemPtr tmTaskPtr)
{
	if (!tmTaskPtr)
		return paramErr;
	InsTime(tmTaskPtr);
	return noErr;
}

OSErr InstallXTimeTask(QElemPtr tmTaskPtr)
{
	if (!tmTaskPtr)
		return paramErr;
	InsXTime(tmTaskPtr);
	return noErr;
}

OSErr PrimeTimeTask(QElemPtr tmTaskPtr, long count)
{
	if (!tmTaskPtr)
		return paramErr;
	PrimeTime(tmTaskPtr, count);
	return noErr;
}

OSErr RemoveTimeTask(QElemPtr tmTaskPtr)
{
	if (!tmTaskPtr)
		return paramErr;
	RmvTime(tmTaskPtr);
	return noErr;
}

// Applications built for the old interface import the UPP calls as functions.
extern "C" TimerUPP NewTimerUPP(TimerProcPtr userRoutine)
{
	return userRoutine;
}

extern "C" void DisposeTimerUPP(TimerUPP userUPP)
{
	(void) userUPP;
}

extern "C" void InvokeTimerUPP(TMTaskPtr tmTaskPtr, TimerUPP userUPP)
{
	// the routine is a program's UPP: a PowerPC program's is a transition vector (MixedModeCallable.h)
	(*_MixedModeCallableProc(userUPP))(tmTaskPtr);
}
