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

#include "FileManagerWork.h"
#include <atomic>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <pthread.h>
#include <utility>

namespace
{
struct WorkQueue
{
	std::mutex mutex;
	std::condition_variable ready;
	std::deque<std::function<void()>> work;
	bool started = false;
	pthread_t worker;
};

// A forked child has no worker thread and may have inherited the mutex locked, so it starts a queue of its own.
std::atomic<WorkQueue*> g_queue{nullptr};

void forgetQueue()
{
	g_queue.store(nullptr);
}

WorkQueue* workQueue()
{
	static const int registered = pthread_atfork(nullptr, nullptr, forgetQueue);
	(void) registered;
	WorkQueue* queue = g_queue.load();
	if (!queue)
	{
		WorkQueue* made = new WorkQueue;
		if (g_queue.compare_exchange_strong(queue, made))
			return made;
		delete made;
	}
	return queue;
}

struct LoopCompletion
{
	std::atomic<unsigned> owners{1};
	std::function<void()> callback;
};

const void* retainCompletion(const void* context)
{
	auto* completion = static_cast<LoopCompletion*>(const_cast<void*>(context));
	++completion->owners;
	return context;
}

void releaseCompletion(const void* context)
{
	auto* completion = static_cast<LoopCompletion*>(const_cast<void*>(context));
	if (--completion->owners == 0)
		delete completion;
}

void invokeCompletion(CFRunLoopTimerRef, void* context)
{
	static_cast<LoopCompletion*>(context)->callback();
}

void* workerMain(void* context)
{
	auto& queue = *static_cast<WorkQueue*>(context);
	for (;;)
	{
		std::function<void()> work;
		{
			std::unique_lock<std::mutex> lock(queue.mutex);
			queue.ready.wait(lock, [&] { return !queue.work.empty(); });
			work = std::move(queue.work.front());
			queue.work.pop_front();
		}
		work();
	}
}
}

OSErr enqueueFileManagerWork(std::function<void()> work)
{
	try
	{
		// The detached worker can wait until process exit.
		WorkQueue* queue = workQueue();
		{
			std::lock_guard<std::mutex> lock(queue->mutex);
			if (!queue->started)
			{
				pthread_t worker;
				if (pthread_create(&worker, nullptr, workerMain, queue) != 0)
					return memFullErr;
				pthread_detach(worker);
				queue->worker = worker;
				queue->started = true;
			}
			queue->work.push_back(std::move(work));
		}
		queue->ready.notify_one();
		return noErr;
	}
	catch (const std::bad_alloc&)
	{
		return memFullErr;
	}
}

bool runFileManagerWorkOnWorker()
{
	WorkQueue* queue = g_queue.load();
	if (!queue)
		return false;
	std::function<void()> work;
	{
		std::lock_guard<std::mutex> lock(queue->mutex);
		if (!queue->started || !pthread_equal(queue->worker, pthread_self()) || queue->work.empty())
			return false;
		work = std::move(queue->work.front());
		queue->work.pop_front();
	}
	work();
	return true;
}

bool postFileManagerCompletion(CFRunLoopRef loop, CFStringRef mode, std::function<void()> completion)
{
	if (!loop)
	{
		completion();
		return true;
	}
	auto* state = new (std::nothrow) LoopCompletion;
	if (!state)
		return false;
	state->callback = std::move(completion);
	CFRunLoopTimerContext context = { 0, state, retainCompletion, releaseCompletion, nullptr };
	CFRunLoopTimerRef timer = CFRunLoopTimerCreate(nullptr, CFAbsoluteTimeGetCurrent(), 0, 0, 0, invokeCompletion, &context);
	releaseCompletion(state);
	if (!timer)
		return false;
	CFRunLoopAddTimer(loop, timer, mode ? mode : kCFRunLoopDefaultMode);
	CFRunLoopWakeUp(loop);
	CFRelease(timer);
	return true;
}
