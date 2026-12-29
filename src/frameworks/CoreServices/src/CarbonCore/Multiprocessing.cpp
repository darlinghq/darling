/*
This file is part of Darling.

Copyright (C) 2012-2026 Lubos Dolezel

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

// Multiprocessing Services: tasks, queues, semaphores, critical regions, events, notifications,
// timers, task storage and the MP memory calls, on pthreads. Every ID is the address of a
// heap object; the registry below is what tells a live ID from a stale or foreign one.

#include <CarbonCore/MultiprocessingInfo.h>
#include <CarbonCore/MacErrors.h>
#include <CarbonCore/MixedModeCallable.h>
#include <CarbonCore/OSUtils.h>
#include <mach/mach_time.h>
#include <malloc/malloc.h>
#include <sched.h>
#include <unistd.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <vector>

namespace
{

struct MPObject
{
	MPOpaqueIDClass kind;
	std::mutex lock;
	std::condition_variable cv;
	bool deleted = false;
	explicit MPObject(MPOpaqueIDClass k) : kind(k) {}
	virtual ~MPObject() {}
};

struct QueueMessage { void* p1; void* p2; void* p3; };

struct MPQueue : MPObject
{
	std::deque<QueueMessage> messages;
	MPQueue() : MPObject(kOpaqueQueueID) {}
};

struct MPSemaphore : MPObject
{
	MPSemaphoreCount value, maximum;
	MPSemaphore(MPSemaphoreCount m, MPSemaphoreCount v) : MPObject(kOpaqueSemaphoreID), value(v), maximum(m) {}
};

struct MPCriticalRegion : MPObject
{
	pthread_t owner = 0;
	bool held = false;
	unsigned depth = 0;
	MPCriticalRegion() : MPObject(kOpaqueCriticalRegionID) {}
};

struct MPEvent : MPObject
{
	MPEventFlags flags = 0;
	MPEvent() : MPObject(kOpaqueEventID) {}
};

struct MPNotification : MPObject
{
	MPOpaqueID target = nullptr;
	void* params[3] = {nullptr, nullptr, nullptr};
	MPNotification() : MPObject(kOpaqueNotificationID) {}
};

struct MPTimer : MPObject
{
	MPOpaqueID target = nullptr;
	void* params[3] = {nullptr, nullptr, nullptr};
	bool armed = false;
	bool preserve = false;
	uint64_t deadline = 0; // nanoseconds on the mach_absolute_time clock
	uint64_t generation = 0;
	MPTimer() : MPObject(kOpaqueTimerID) {}
};

struct MPTask : MPObject
{
	pthread_t thread = 0;
	bool foreign = false; // a thread that was not made by MPCreateTask
	bool finished = false;
	MPQueueID notifyQueue = nullptr;
	void* term1 = nullptr;
	void* term2 = nullptr;
	TaskProc entry = nullptr;
	void* parameter = nullptr;
	std::vector<TaskStorageValue> storage;
	MPTaskWeight weight = 100;
	OSType type = 0;
	bool terminating = false;
	OSStatus terminationStatus = 0;
	OSStatus exitStatus = 0;
	std::weak_ptr<MPObject> blockedOn; // the object this task waits on, so that a terminate can wake it
	MPTask() : MPObject(kOpaqueTaskID) {}
};

std::mutex g_registryLock;

// The object an ID names, or null. The reference count keeps it alive while a call uses it.
std::shared_ptr<MPObject> lookup(void* id, MPOpaqueIDClass kind);
std::unordered_map<void*, std::shared_ptr<MPObject>>& objects()
{
	static auto* m = new std::unordered_map<void*, std::shared_ptr<MPObject>>;
	return *m;
}

std::shared_ptr<MPObject> lookup(void* id, MPOpaqueIDClass kind)
{
	std::lock_guard<std::mutex> g(g_registryLock);
	auto it = objects().find(id);
	if (it == objects().end() || (kind != kOpaqueAnyID && it->second->kind != kind))
		return nullptr;
	return it->second;
}

template <typename T>
std::shared_ptr<T> lookupAs(void* id, MPOpaqueIDClass kind)
{
	return std::static_pointer_cast<T>(lookup(id, kind));
}

void* registerObject(const std::shared_ptr<MPObject>& obj)
{
	std::lock_guard<std::mutex> g(g_registryLock);
	void* id = obj.get();
	objects()[id] = obj;
	return id;
}

std::shared_ptr<MPObject> unregisterObject(void* id, MPOpaqueIDClass kind)
{
	std::lock_guard<std::mutex> g(g_registryLock);
	auto it = objects().find(id);
	if (it == objects().end() || it->second->kind != kind)
		return nullptr;
	auto obj = it->second;
	objects().erase(it);
	return obj;
}

uint64_t nowNanoseconds()
{
	static mach_timebase_info_data_t tb;
	static std::once_flag once;
	std::call_once(once, [] { mach_timebase_info(&tb); });
	return mach_absolute_time() * tb.numer / tb.denom;
}

uint64_t nanosecondsToAbsolute(uint64_t ns)
{
	mach_timebase_info_data_t tb;
	mach_timebase_info(&tb);
	return ns * tb.denom / tb.numer;
}

uint64_t absoluteToNanoseconds(uint64_t t)
{
	mach_timebase_info_data_t tb;
	mach_timebase_info(&tb);
	return t * tb.numer / tb.denom;
}

uint64_t wideValue(const AbsoluteTime* t)
{
	return ((uint64_t) t->hi << 32) | t->lo;
}

void setWide(AbsoluteTime* t, uint64_t v)
{
	t->lo = (UInt32) v;
	t->hi = (UInt32) (v >> 32);
}

// A Duration is milliseconds when positive and microseconds when negative.
bool durationDeadline(Duration timeout, std::chrono::steady_clock::time_point* deadline, bool* forever)
{
	*forever = false;
	if (timeout == kDurationForever)
	{
		*forever = true;
		return true;
	}
	std::chrono::nanoseconds ns(0);
	if (timeout > 0)
		ns = std::chrono::milliseconds(timeout);
	else if (timeout < 0)
		ns = std::chrono::microseconds(-(int64_t) timeout);
	*deadline = std::chrono::steady_clock::now() + ns;
	return true;
}

thread_local MPTask* t_currentTask = nullptr;

// The task the calling thread runs, if MP created it or it already used MP.
bool currentTaskIsTerminating()
{
	MPTask* t = t_currentTask;
	return t && t->terminating;
}

// Waits on the object's condition variable until pred() holds, the object is deleted or the
// timeout passes. Returns noErr, kMPDeletedErr or kMPTimeoutErr, with the lock of the object still held, so that
// the caller takes what it waited for before anyone else can. A task that is being terminated leaves here, with no
// lock held. Thread cancellation is held off while waiting: a cancelled
// condition wait would leave the object's mutex locked.
template <typename Pred>
OSStatus waitFor(const std::shared_ptr<MPObject>& objRef, std::unique_lock<std::mutex>& lk, Duration timeout, Pred pred)
{
	MPObject* obj = objRef.get();
	std::chrono::steady_clock::time_point deadline;
	bool forever;
	durationDeadline(timeout, &deadline, &forever);

	int oldState;
	pthread_setcancelstate(PTHREAD_CANCEL_DISABLE, &oldState);
	MPTask* self = t_currentTask;
	if (self)
	{
		std::lock_guard<std::mutex> tl(self->lock);
		self->blockedOn = objRef;
	}
	OSStatus result;
	while (true)
	{
		if (currentTaskIsTerminating())
		{
			lk.unlock();
			pthread_exit(nullptr);
		}
		if (obj->deleted)
		{
			result = kMPDeletedErr;
			break;
		}
		if (pred())
		{
			result = noErr;
			break;
		}
		if (forever)
			obj->cv.wait(lk);
		else if (obj->cv.wait_until(lk, deadline) == std::cv_status::timeout)
		{
			result = obj->deleted ? kMPDeletedErr : (pred() ? noErr : kMPTimeoutErr);
			break;
		}
	}
	if (self)
	{
		// The lock of the object stays held, as it was when the task registered itself above (task locks are leaves):
		// the callers take what they waited for (the count of a semaphore, a critical region, the message of a queue,
		// the flags of an event) in the same hold of that lock, so that no other task can take it in between.
		std::lock_guard<std::mutex> tl(self->lock);
		self->blockedOn.reset();
	}
	pthread_setcancelstate(oldState, nullptr);
	return result;
}

void wakeAndMarkDeleted(MPObject* obj)
{
	std::lock_guard<std::mutex> lk(obj->lock);
	obj->deleted = true;
	obj->cv.notify_all();
}

OSStatus notifyQueueObject(MPQueueID queue, void* p1, void* p2, void* p3)
{
	auto q = lookupAs<MPQueue>(queue, kOpaqueQueueID);
	if (!q)
		return kMPInvalidIDErr;
	std::lock_guard<std::mutex> lk(q->lock);
	if (q->deleted)
		return kMPInvalidIDErr;
	q->messages.push_back({p1, p2, p3});
	q->cv.notify_one();
	return noErr;
}

OSStatus signalSemaphoreObject(MPSemaphoreID sem)
{
	auto s = lookupAs<MPSemaphore>(sem, kOpaqueSemaphoreID);
	if (!s)
		return kMPInvalidIDErr;
	std::lock_guard<std::mutex> lk(s->lock);
	if (s->value >= s->maximum)
		return kMPInsufficientResourcesErr;
	s->value++;
	s->cv.notify_one();
	return noErr;
}

OSStatus setEventObject(MPEventID event, MPEventFlags flags)
{
	auto e = lookupAs<MPEvent>(event, kOpaqueEventID);
	if (!e)
		return kMPInvalidIDErr;
	std::lock_guard<std::mutex> lk(e->lock);
	e->flags |= flags;
	e->cv.notify_one();
	return noErr;
}

// What happens when a timer expires or a notification is caused: the named object is signalled
// (a queue gets the three parameters, a semaphore is signalled, an event gets the first
// parameter as flags, a notification is caused in turn).
OSStatus causeNotificationTarget(MPOpaqueID target, void* params[3], int depth = 0);

OSStatus causeNotificationTarget(MPOpaqueID target, void* params[3], int depth)
{
	auto obj = lookup(target, kOpaqueAnyID);
	if (!obj)
		return kMPInvalidIDErr;
	switch (obj->kind)
	{
		case kOpaqueQueueID:
			return notifyQueueObject((MPQueueID) target, params[0], params[1], params[2]);
		case kOpaqueSemaphoreID:
			return signalSemaphoreObject((MPSemaphoreID) target);
		case kOpaqueEventID:
			return setEventObject((MPEventID) target, (MPEventFlags) (uintptr_t) params[0]);
		case kOpaqueNotificationID:
		{
			if (depth > 8)
				return kMPInsufficientResourcesErr;
			auto n = std::static_pointer_cast<MPNotification>(obj);
			MPOpaqueID next;
			void* p[3];
			{
				std::lock_guard<std::mutex> lk(n->lock);
				next = n->target;
				memcpy(p, n->params, sizeof(p));
			}
			return next ? causeNotificationTarget(next, p, depth + 1) : (OSStatus) noErr;
		}
		default:
			return kMPInvalidIDErr;
	}
}

// ---- Tasks ----

// Slots of task storage; an index is in use while its slot is true.
std::mutex g_storageLock;
std::vector<bool>& storageSlots()
{
	static auto* s = new std::vector<bool>;
	return *s;
}
// The first index handed out; the lower numbers are not given to callers.
const TaskStorageIndex kFirstStorageIndex = 264;
const size_t kMaxStorageIndexes = 1024;

pthread_key_t foreignTaskKey();

MPTask* currentTask()
{
	if (t_currentTask)
		return t_currentTask;
	// A thread MP did not create (the main thread, a pthread) is a task too.
	auto task = std::make_shared<MPTask>();
	task->thread = pthread_self();
	task->foreign = true;
	registerObject(task);
	pthread_setspecific(foreignTaskKey(), task.get());
	t_currentTask = task.get();
	return t_currentTask;
}

void finishTask(MPTask* task)
{
	MPQueueID queue;
	OSStatus status;
	{
		std::lock_guard<std::mutex> lk(task->lock);
		task->finished = true;
		queue = task->notifyQueue;
		status = task->terminating ? task->terminationStatus : task->exitStatus;
	}
	// The queue gets the two termination parameters and the status
	if (queue)
		notifyQueueObject(queue, task->term1, task->term2, (void*) (intptr_t) status);
	// The ID of a finished task is no longer valid
	unregisterObject(task, kOpaqueTaskID);
}

void taskCleanup(void* arg)
{
	finishTask(static_cast<MPTask*>(arg));
}

// Ends the task of a thread MP did not create when that thread exits: its ID must not name a dead thread.
void foreignTaskExit(void* arg)
{
	t_currentTask = nullptr;
	finishTask(static_cast<MPTask*>(arg));
}

pthread_key_t foreignTaskKey()
{
	static const pthread_key_t key = [] {
		pthread_key_t k;
		pthread_key_create(&k, foreignTaskExit);
		return k;
	}();
	return key;
}

void* taskThread(void* arg)
{
	std::shared_ptr<MPObject> keep = lookup(arg, kOpaqueTaskID);
	MPTask* task = static_cast<MPTask*>(arg);
	t_currentTask = task;
	// Runs when the entry point returns, when it calls MPExit and when the task is terminated
	pthread_cleanup_push(taskCleanup, task);
	task->exitStatus = task->entry(task->parameter);
	pthread_cleanup_pop(1);
	return nullptr;
}

} // namespace

Boolean _MPIsFullyInitialized(void)
{
	return true;
}

void _MPLibraryVersion(const char** versionCString, UInt32* major, UInt32* minor, UInt32* release, UInt32* revision)
{
	if (versionCString) *versionCString = MP_API_Version;
	if (major) *major = MPLibrary_MajorVersion;
	if (minor) *minor = MPLibrary_MinorVersion;
	if (release) *release = MPLibrary_Release;
	if (revision) *revision = MPLibrary_DevelopmentRevision;
}

Boolean _MPLibraryIsCompatible(const char* versionCString, UInt32 major, UInt32 minor, UInt32 release, UInt32 revision)
{
	// Compatible with any request not newer than the version we present.
	if (major != MPLibrary_MajorVersion)
		return major < MPLibrary_MajorVersion;
	return minor <= MPLibrary_MinorVersion;
}

ItemCount MPProcessors(void)
{
	return (ItemCount) sysconf(_SC_NPROCESSORS_CONF);
}

ItemCount MPProcessorsScheduled(void)
{
	return (ItemCount) sysconf(_SC_NPROCESSORS_ONLN);
}

OSStatus MPCreateTask(TaskProc entryPoint, void* parameter, ByteCount stackSize, MPQueueID notifyQueue,
	void* terminationParameter1, void* terminationParameter2, MPTaskOptions options, MPTaskID* task)
{
	if (!entryPoint || !task)
		return paramErr;
	if (notifyQueue && !lookup(notifyQueue, kOpaqueQueueID))
		return kMPInvalidIDErr;

	auto t = std::make_shared<MPTask>();
	t->entry = entryPoint;
	t->parameter = parameter;
	t->notifyQueue = notifyQueue;
	t->term1 = terminationParameter1;
	t->term2 = terminationParameter2;
	void* id = registerObject(t);

	pthread_attr_t attr;
	pthread_attr_init(&attr);
	pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
	if (stackSize)
	{
		if (stackSize < PTHREAD_STACK_MIN)
			stackSize = PTHREAD_STACK_MIN;
		pthread_attr_setstacksize(&attr, (stackSize + 4095) & ~(size_t) 4095);
	}
	int err = pthread_create(&t->thread, &attr, taskThread, id);
	pthread_attr_destroy(&attr);
	if (err != 0)
	{
		unregisterObject(id, kOpaqueTaskID);
		return kMPInsufficientResourcesErr;
	}
	*task = (MPTaskID) id;
	return noErr;
}

OSStatus MPTerminateTask(MPTaskID task, OSStatus terminationStatus)
{
	auto t = lookupAs<MPTask>(task, kOpaqueTaskID);
	if (!t)
		return kMPInvalidIDErr;
	if (t.get() == t_currentTask)
		MPExit(terminationStatus);

	std::shared_ptr<MPObject> blocked;
	{
		std::lock_guard<std::mutex> lk(t->lock);
		if (t->foreign)
			return paramErr;
		t->terminating = true;
		t->terminationStatus = terminationStatus;
		blocked = t->blockedOn.lock();
		// A task that runs user code is stopped at its next cancellation point; one that waits
		// in an MP call is woken below and leaves there.
		pthread_cancel(t->thread);
	}
	if (blocked)
	{
		std::lock_guard<std::mutex> lk(blocked->lock);
		blocked->cv.notify_all();
	}
	return noErr;
}

OSStatus MPSetTaskWeight(MPTaskID task, MPTaskWeight weight)
{
	auto t = lookupAs<MPTask>(task, kOpaqueTaskID);
	if (!t)
		return kMPInvalidIDErr;
	std::lock_guard<std::mutex> lk(t->lock);
	t->weight = weight;
	return noErr;
}

Boolean MPTaskIsPreemptive(MPTaskID task)
{
	return lookup(task, kOpaqueTaskID) != nullptr;
}

void MPExit(OSStatus status)
{
	MPTask* t = t_currentTask;
	if (t && !t->foreign)
	{
		t->exitStatus = status;
		pthread_exit(nullptr);
	}
	pthread_exit(nullptr);
}

void MPYield(void)
{
	sched_yield();
}

MPTaskID MPCurrentTaskID(void)
{
	return (MPTaskID) currentTask();
}

OSStatus MPSetTaskType(MPTaskID task, OSType taskType)
{
	auto t = lookupAs<MPTask>(task, kOpaqueTaskID);
	if (!t)
		return kMPInvalidIDErr;
	std::lock_guard<std::mutex> lk(t->lock);
	t->type = taskType;
	return noErr;
}

// ---- Task storage ----

OSStatus MPAllocateTaskStorageIndex(TaskStorageIndex* taskIndex)
{
	if (!taskIndex)
		return paramErr;
	std::lock_guard<std::mutex> g(g_storageLock);
	auto& slots = storageSlots();
	for (size_t i = 0; i < slots.size(); i++)
	{
		if (!slots[i])
		{
			slots[i] = true;
			*taskIndex = kFirstStorageIndex + i;
			return noErr;
		}
	}
	if (slots.size() >= kMaxStorageIndexes)
		return kMPInsufficientResourcesErr;
	slots.push_back(true);
	*taskIndex = kFirstStorageIndex + slots.size() - 1;
	return noErr;
}

static bool storageIndexInUse(TaskStorageIndex index)
{
	std::lock_guard<std::mutex> g(g_storageLock);
	auto& slots = storageSlots();
	return index >= kFirstStorageIndex && index - kFirstStorageIndex < slots.size() && slots[index - kFirstStorageIndex];
}

OSStatus MPDeallocateTaskStorageIndex(TaskStorageIndex taskIndex)
{
	std::lock_guard<std::mutex> g(g_storageLock);
	auto& slots = storageSlots();
	if (taskIndex < kFirstStorageIndex || taskIndex - kFirstStorageIndex >= slots.size() || !slots[taskIndex - kFirstStorageIndex])
		return kMPInsufficientResourcesErr;
	slots[taskIndex - kFirstStorageIndex] = false;
	return noErr;
}

OSStatus MPSetTaskStorageValue(TaskStorageIndex taskIndex, TaskStorageValue value)
{
	if (!storageIndexInUse(taskIndex))
		return kMPInsufficientResourcesErr;
	MPTask* t = currentTask();
	std::lock_guard<std::mutex> lk(t->lock);
	size_t slot = taskIndex - kFirstStorageIndex;
	if (t->storage.size() <= slot)
		t->storage.resize(slot + 1, nullptr);
	t->storage[slot] = value;
	return noErr;
}

TaskStorageValue MPGetTaskStorageValue(TaskStorageIndex taskIndex)
{
	if (!storageIndexInUse(taskIndex))
		return nullptr;
	MPTask* t = currentTask();
	std::lock_guard<std::mutex> lk(t->lock);
	size_t slot = taskIndex - kFirstStorageIndex;
	return slot < t->storage.size() ? t->storage[slot] : nullptr;
}

// ---- Queues ----

OSStatus MPCreateQueue(MPQueueID* queue)
{
	if (!queue)
		return paramErr;
	*queue = (MPQueueID) registerObject(std::make_shared<MPQueue>());
	return noErr;
}

OSStatus MPDeleteQueue(MPQueueID queue)
{
	auto q = unregisterObject(queue, kOpaqueQueueID);
	if (!q)
		return kMPInvalidIDErr;
	wakeAndMarkDeleted(q.get());
	return noErr;
}

OSStatus MPNotifyQueue(MPQueueID queue, void* param1, void* param2, void* param3)
{
	return notifyQueueObject(queue, param1, param2, param3);
}

OSStatus MPWaitOnQueue(MPQueueID queue, void** param1, void** param2, void** param3, Duration timeout)
{
	auto q = lookupAs<MPQueue>(queue, kOpaqueQueueID);
	if (!q)
		return kMPInvalidIDErr;
	std::unique_lock<std::mutex> lk(q->lock);
	OSStatus err = waitFor(q, lk, timeout, [&] { return !q->messages.empty(); });
	if (err != noErr)
		return err;
	QueueMessage m = q->messages.front();
	q->messages.pop_front();
	if (param1) *param1 = m.p1;
	if (param2) *param2 = m.p2;
	if (param3) *param3 = m.p3;
	return noErr;
}

OSStatus MPSetQueueReserve(MPQueueID queue, ItemCount count)
{
	// Messages are kept in memory that grows on demand: there is nothing to reserve.
	if (!lookup(queue, kOpaqueQueueID))
		return kMPInvalidIDErr;
	return noErr;
}

// ---- Semaphores ----

OSStatus MPCreateSemaphore(MPSemaphoreCount maximumValue, MPSemaphoreCount initialValue, MPSemaphoreID* semaphore)
{
	if (!semaphore || initialValue > maximumValue)
		return paramErr;
	*semaphore = (MPSemaphoreID) registerObject(std::make_shared<MPSemaphore>(maximumValue, initialValue));
	return noErr;
}

OSStatus MPDeleteSemaphore(MPSemaphoreID semaphore)
{
	auto s = unregisterObject(semaphore, kOpaqueSemaphoreID);
	if (!s)
		return kMPInvalidIDErr;
	wakeAndMarkDeleted(s.get());
	return noErr;
}

OSStatus MPSignalSemaphore(MPSemaphoreID semaphore)
{
	return signalSemaphoreObject(semaphore);
}

// QUIRK: a wait on the null ID succeeds at once (any other ID that is not a semaphore gives kMPInvalidIDErr).
// Not documented. Evidence: black-box observation on macOS 10.14.4 i386 (tier 2),
// vd-upstream/mac-probes/rl1202-mp-probe.c.
// Test: tests/src/mp_services.c (mp_quirk_wait_on_null_semaphore)
OSStatus MPWaitOnSemaphore(MPSemaphoreID semaphore, Duration timeout)
{
	if (!semaphore)
		return noErr;
	auto s = lookupAs<MPSemaphore>(semaphore, kOpaqueSemaphoreID);
	if (!s)
		return kMPInvalidIDErr;
	std::unique_lock<std::mutex> lk(s->lock);
	OSStatus err = waitFor(s, lk, timeout, [&] { return s->value > 0; });
	if (err == noErr)
		s->value--;
	return err;
}

// ---- Critical regions: owned by one task, which may enter it again ----

OSStatus MPCreateCriticalRegion(MPCriticalRegionID* criticalRegion)
{
	if (!criticalRegion)
		return paramErr;
	*criticalRegion = (MPCriticalRegionID) registerObject(std::make_shared<MPCriticalRegion>());
	return noErr;
}

OSStatus MPDeleteCriticalRegion(MPCriticalRegionID criticalRegion)
{
	auto r = unregisterObject(criticalRegion, kOpaqueCriticalRegionID);
	if (!r)
		return kMPInvalidIDErr;
	wakeAndMarkDeleted(r.get());
	return noErr;
}

OSStatus MPEnterCriticalRegion(MPCriticalRegionID criticalRegion, Duration timeout)
{
	auto r = lookupAs<MPCriticalRegion>(criticalRegion, kOpaqueCriticalRegionID);
	if (!r)
		return kMPInvalidIDErr;
	pthread_t self = pthread_self();
	std::unique_lock<std::mutex> lk(r->lock);
	if (r->held && pthread_equal(r->owner, self))
	{
		r->depth++;
		return noErr;
	}
	OSStatus err = waitFor(r, lk, timeout, [&] { return !r->held; });
	if (err == noErr)
	{
		r->held = true;
		r->owner = self;
		r->depth = 1;
	}
	return err;
}

OSStatus MPExitCriticalRegion(MPCriticalRegionID criticalRegion)
{
	auto r = lookupAs<MPCriticalRegion>(criticalRegion, kOpaqueCriticalRegionID);
	if (!r)
		return kMPInvalidIDErr;
	std::lock_guard<std::mutex> lk(r->lock);
	if (!r->held || !pthread_equal(r->owner, pthread_self()))
		return kMPInsufficientResourcesErr;
	if (--r->depth == 0)
	{
		r->held = false;
		r->cv.notify_one();
	}
	return noErr;
}

// ---- Events ----

OSStatus MPCreateEvent(MPEventID* event)
{
	if (!event)
		return paramErr;
	*event = (MPEventID) registerObject(std::make_shared<MPEvent>());
	return noErr;
}

OSStatus MPDeleteEvent(MPEventID event)
{
	auto e = unregisterObject(event, kOpaqueEventID);
	if (!e)
		return kMPInvalidIDErr;
	wakeAndMarkDeleted(e.get());
	return noErr;
}

OSStatus MPSetEvent(MPEventID event, MPEventFlags flags)
{
	return setEventObject(event, flags);
}

OSStatus MPWaitForEvent(MPEventID event, MPEventFlags* flags, Duration timeout)
{
	auto e = lookupAs<MPEvent>(event, kOpaqueEventID);
	if (!e)
		return kMPInvalidIDErr;
	std::unique_lock<std::mutex> lk(e->lock);
	OSStatus err = waitFor(e, lk, timeout, [&] { return e->flags != 0; });
	if (err != noErr)
		return err;
	if (flags)
		*flags = e->flags;
	e->flags = 0;
	return noErr;
}

// ---- Notifications ----

OSStatus MPCreateNotification(MPNotificationID* notificationID)
{
	if (!notificationID)
		return paramErr;
	*notificationID = (MPNotificationID) registerObject(std::make_shared<MPNotification>());
	return noErr;
}

OSStatus MPDeleteNotification(MPNotificationID notificationID)
{
	auto n = unregisterObject(notificationID, kOpaqueNotificationID);
	if (!n)
		return kMPInvalidIDErr;
	wakeAndMarkDeleted(n.get());
	return noErr;
}

OSStatus MPModifyNotification(MPNotificationID notificationID, MPOpaqueID anID, void* notifyParam1, void* notifyParam2, void* notifyParam3)
{
	auto n = lookupAs<MPNotification>(notificationID, kOpaqueNotificationID);
	if (!n)
		return kMPInvalidIDErr;
	if (anID && !lookup(anID, kOpaqueAnyID))
		return kMPInvalidIDErr;
	std::lock_guard<std::mutex> lk(n->lock);
	n->target = anID;
	n->params[0] = notifyParam1;
	n->params[1] = notifyParam2;
	n->params[2] = notifyParam3;
	return noErr;
}

OSStatus MPModifyNotificationParameters(MPNotificationID notificationID, MPOpaqueIDClass kind, void* notifyParam1, void* notifyParam2, void* notifyParam3)
{
	auto n = lookupAs<MPNotification>(notificationID, kOpaqueNotificationID);
	if (!n)
		return kMPInvalidIDErr;
	std::lock_guard<std::mutex> lk(n->lock);
	if (n->target)
	{
		auto target = lookup(n->target, kOpaqueAnyID);
		if (target && kind != kOpaqueAnyID && target->kind != kind)
			return paramErr;
	}
	n->params[0] = notifyParam1;
	n->params[1] = notifyParam2;
	n->params[2] = notifyParam3;
	return noErr;
}

OSStatus MPCauseNotification(MPNotificationID notificationID)
{
	auto n = lookupAs<MPNotification>(notificationID, kOpaqueNotificationID);
	if (!n)
		return kMPInvalidIDErr;
	MPOpaqueID target;
	void* params[3];
	{
		std::lock_guard<std::mutex> lk(n->lock);
		target = n->target;
		memcpy(params, n->params, sizeof(params));
	}
	// A notification with nothing to notify does nothing
	if (!target)
		return noErr;
	return causeNotificationTarget(target, params);
}

// ---- Timers ----

namespace
{

// One thread serves every armed timer: it sleeps until the earliest deadline.
struct TimerService
{
	std::mutex lock;
	std::condition_variable cv;
	std::multimap<uint64_t, std::pair<MPTimer*, uint64_t>> pending; // deadline -> (timer, generation)
	bool started = false;
};

TimerService& timerService()
{
	static auto* s = new TimerService;
	return *s;
}

void timerThreadMain()
{
	TimerService& svc = timerService();
	std::unique_lock<std::mutex> lk(svc.lock);
	while (true)
	{
		if (svc.pending.empty())
		{
			svc.cv.wait(lk);
			continue;
		}
		auto first = svc.pending.begin();
		uint64_t now = nowNanoseconds();
		if (first->first > now)
		{
			svc.cv.wait_for(lk, std::chrono::nanoseconds(first->first - now));
			continue;
		}
		MPTimer* raw = first->second.first;
		uint64_t gen = first->second.second;
		svc.pending.erase(first);
		lk.unlock();

		std::shared_ptr<MPTimer> timer;
		{
			std::lock_guard<std::mutex> g(g_registryLock);
			auto it = objects().find(raw);
			if (it != objects().end() && it->second->kind == kOpaqueTimerID)
				timer = std::static_pointer_cast<MPTimer>(it->second);
		}
		if (timer)
		{
			MPOpaqueID target = nullptr;
			void* params[3];
			bool preserve = false, fire = false;
			{
				std::lock_guard<std::mutex> tl(timer->lock);
				if (timer->armed && timer->generation == gen)
				{
					timer->armed = false;
					fire = true;
					target = timer->target;
					preserve = timer->preserve;
					memcpy(params, timer->params, sizeof(params));
				}
			}
			if (fire)
			{
				if (target)
					causeNotificationTarget(target, params);
				// Unless it was armed to preserve its ID, a timer is gone once it has expired
				if (!preserve)
					unregisterObject(raw, kOpaqueTimerID);
			}
		}
		lk.lock();
	}
}

void scheduleTimer(MPTimer* timer, uint64_t deadline, uint64_t generation)
{
	TimerService& svc = timerService();
	std::lock_guard<std::mutex> lk(svc.lock);
	if (!svc.started)
	{
		svc.started = true;
		pthread_t t;
		pthread_attr_t attr;
		pthread_attr_init(&attr);
		pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
		pthread_create(&t, &attr, [](void*) -> void* { timerThreadMain(); return nullptr; }, nullptr);
		pthread_attr_destroy(&attr);
	}
	svc.pending.insert({deadline, {timer, generation}});
	svc.cv.notify_all();
}

} // namespace

OSStatus MPDelayUntil(AbsoluteTime* expirationTime)
{
	if (!expirationTime)
		return paramErr;
	uint64_t target = absoluteToNanoseconds(wideValue(expirationTime));
	while (true)
	{
		uint64_t now = nowNanoseconds();
		if (now >= target)
			return noErr;
		uint64_t left = target - now;
		struct timespec ts = { (time_t) (left / 1000000000ull), (long) (left % 1000000000ull) };
		nanosleep(&ts, nullptr);
	}
}

OSStatus MPCreateTimer(MPTimerID* timerID)
{
	if (!timerID)
		return paramErr;
	*timerID = (MPTimerID) registerObject(std::make_shared<MPTimer>());
	return noErr;
}

OSStatus MPDeleteTimer(MPTimerID timerID)
{
	auto t = unregisterObject(timerID, kOpaqueTimerID);
	if (!t)
		return kMPInvalidIDErr;
	std::lock_guard<std::mutex> lk(t->lock);
	static_cast<MPTimer*>(t.get())->armed = false;
	t->deleted = true;
	return noErr;
}

OSStatus MPSetTimerNotify(MPTimerID timerID, MPOpaqueID anID, void* notifyParam1, void* notifyParam2, void* notifyParam3)
{
	auto t = lookupAs<MPTimer>(timerID, kOpaqueTimerID);
	if (!t)
		return kMPInvalidIDErr;
	if (anID && !lookup(anID, kOpaqueAnyID))
		return kMPInvalidIDErr;
	std::lock_guard<std::mutex> lk(t->lock);
	t->target = anID;
	t->params[0] = notifyParam1;
	t->params[1] = notifyParam2;
	t->params[2] = notifyParam3;
	return noErr;
}

OSStatus MPArmTimer(MPTimerID timerID, AbsoluteTime* expirationTime, OptionBits options)
{
	auto t = lookupAs<MPTimer>(timerID, kOpaqueTimerID);
	if (!t)
		return kMPInvalidIDErr;
	if (!expirationTime)
		return paramErr;

	uint64_t now = nowNanoseconds();
	uint64_t deadline;
	if (options & kMPTimeIsDurationMask)
	{
		// The time is a Duration (milliseconds, or microseconds when negative) from now
		Duration d = (Duration) expirationTime->lo;
		int64_t ns = d >= 0 ? (int64_t) d * 1000000 : -(int64_t) d * 1000;
		if (d == kDurationForever)
			ns = INT64_MAX / 4;
		deadline = now + ns;
	}
	else if (options & kMPTimeIsDeltaMask)
		deadline = now + absoluteToNanoseconds(wideValue(expirationTime));
	else
		deadline = absoluteToNanoseconds(wideValue(expirationTime));

	uint64_t generation;
	{
		std::lock_guard<std::mutex> lk(t->lock);
		generation = ++t->generation;
		t->armed = true;
		t->preserve = (options & kMPPreserveTimerIDMask) != 0;
		t->deadline = deadline;
	}
	scheduleTimer(t.get(), deadline, generation);
	return noErr;
}

OSStatus MPCancelTimer(MPTimerID timerID, AbsoluteTime* timeRemaining)
{
	auto t = lookupAs<MPTimer>(timerID, kOpaqueTimerID);
	if (!t)
		return kMPInvalidIDErr;
	uint64_t remaining = 0;
	{
		std::lock_guard<std::mutex> lk(t->lock);
		if (t->armed)
		{
			uint64_t now = nowNanoseconds();
			remaining = t->deadline > now ? t->deadline - now : 0;
			t->armed = false;
			t->generation++;
		}
	}
	if (timeRemaining)
		setWide(timeRemaining, nanosecondsToAbsolute(remaining));
	return noErr;
}

// ---- Memory ----

LogicalAddress MPAllocateAligned(ByteCount size, UInt8 alignment, OptionBits options)
{
	size_t align;
	if (alignment == kMPAllocateVMPageAligned)
		align = (size_t) getpagesize();
	else if (alignment == kMPAllocateInterlockAligned)
		align = 64;
	else if (alignment > kMPAllocateMaxAlignment)
		return nullptr;
	else
		align = alignment < 3 ? 8 : (size_t) 1 << alignment;
	if (align < sizeof(void*))
		align = sizeof(void*);

	void* p = nullptr;
	if (posix_memalign(&p, align, size ? size : 1) != 0)
		return nullptr;
	if (options & kMPAllocateClearMask)
		memset(p, 0, size);
	return p;
}

LogicalAddress MPAllocate(ByteCount size)
{
	return MPAllocateAligned(size, kMPAllocateDefaultAligned, 0);
}

void MPFree(LogicalAddress object)
{
	free(object);
}

// The size of the block as the allocator has it, at least the size asked for. macOS reports the allocator's block
// size too, so the figure differs between blocks and between runs.
ByteCount MPGetAllocatedBlockSize(LogicalAddress object)
{
	return object ? malloc_size(object) : 0;
}

void MPBlockCopy(LogicalAddress source, LogicalAddress destination, ByteCount size)
{
	memmove(destination, source, size);
}

void MPBlockClear(LogicalAddress address, ByteCount size)
{
	memset(address, 0, size);
}

void* MPRemoteCall(MPRemoteProcedure remoteProc, void* parameter, MPRemoteContext context)
{
	// There is no separate "owning process" context to switch to: the procedure runs on the caller.
	return remoteProc ? remoteProc(parameter) : nullptr;
}

#if !__LP64__
void MPDataToCode(LogicalAddress address, ByteCount size) { MakeDataExecutable(address, size); }
void* MPRemoteCallCFM(MPRemoteProcedure remoteProc, void* parameter, MPRemoteContext context)
{
	return remoteProc ? MPRemoteCall(_MixedModeCallableProc(remoteProc), parameter, context) : nullptr;
}
#endif

#if !__LP64__
namespace
{
MPProcessID ownProcessID()
{
	return reinterpret_cast<MPProcessID>(static_cast<uintptr_t>(getpid()));
}
}

// QUIRK: tasks have no exception handlers and no debuggers: these calls fail for any argument, as on Mac OS X 10.14.4
// (i386, observed through this API, tier 2). Test: carboncore_multiprocessing_info.
OSStatus MPSetExceptionHandler(MPTaskID task, MPQueueID exceptionQ)
{
	return kMPInsufficientResourcesErr;
}

OSStatus MPDisposeTaskException(MPTaskID task, OptionBits action)
{
	return kMPInsufficientResourcesErr;
}

OSStatus MPExtractTaskState(MPTaskID task, MPTaskStateKind kind, void* info)
{
	return kMPInsufficientResourcesErr;
}

OSStatus MPSetTaskState(MPTaskID task, MPTaskStateKind kind, void* info)
{
	return kMPInsufficientResourcesErr;
}

OSStatus MPThrowException(MPTaskID task, MPExceptionKind kind)
{
	return unimpErr;
}

OSStatus MPRegisterDebugger(MPQueueID queue, MPDebuggerLevel level)
{
	return unimpErr;
}

OSStatus MPUnregisterDebugger(MPQueueID queue)
{
	return unimpErr;
}

OSStatus MPGetNextCpuID(MPCoherenceID owningCoherenceID, MPCpuID* cpuID)
{
	if (!cpuID)
		return paramErr;
	// The default coherence group contains the processors MPProcessors() counts.
	if (owningCoherenceID)
		return kMPInvalidIDErr;
	uintptr_t index = reinterpret_cast<uintptr_t>(*cpuID);
	if (index >= MPProcessors())
	{
		*cpuID = nullptr;
		return kMPIterationEndErr;
	}
	*cpuID = reinterpret_cast<MPCpuID>(index + 1);
	return noErr;
}

OSStatus MPGetNextTaskID(MPProcessID owningProcessID, MPTaskID* taskID)
{
	if (!taskID)
		return paramErr;
	// A null owner selects this process; there is no cross-process MP object registry.
	if (owningProcessID && owningProcessID != ownProcessID())
		return kMPInvalidIDErr;
	currentTask();
	std::lock_guard<std::mutex> lock(g_registryLock);
	uintptr_t previous = reinterpret_cast<uintptr_t>(*taskID);
	uintptr_t next = 0;
	for (const auto& pair : objects())
	{
		uintptr_t id = reinterpret_cast<uintptr_t>(pair.first);
		if (pair.second->kind == kOpaqueTaskID && id > previous && (!next || id < next))
			next = id;
	}
	*taskID = reinterpret_cast<MPTaskID>(next);
	return next ? noErr : (OSStatus) kMPIterationEndErr;
}
#endif
