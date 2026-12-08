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

// The PulseAudio main loop of the ppc slice. Mac OS X 10.5 has no libdispatch, so PADispatchMainLoop is a thread that
// runs posted functions and polls the descriptors of the library's I/O events, as pa_mainloop does, and calls the
// library's callbacks on itself. The library is only ever called on this thread (see AudioHardwareImplPA::syncPA), so
// its callbacks, and the functions of the loop's API that it calls from them, run on one thread. The functions of the
// API can also be called from the thread that sets the context up, while the loop is suspended; the state of the
// events is protected by a mutex for that.

#ifdef __ppc__

#include "PADispatchMainLoop.h"
#include "PASupport.h"
#include <algorithm>
#include <atomic>
#include <deque>
#include <memory>
#include <thread>
#include <vector>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <sys/time.h>
#include <unistd.h>

namespace
{
struct IOEvent
{
	void* loop;
	int fd;
	pa_io_event_flags_t events;
	pa_io_event_cb_t callback;
	pa_io_event_destroy_cb_t destroy = nullptr;
	void* userdata;
	bool freed = false;
};

struct TimeEvent
{
	void* loop;
	bool enabled;
	struct timeval when;
	pa_time_event_cb_t callback;
	pa_time_event_destroy_cb_t destroy = nullptr;
	void* userdata;
	bool freed = false;
};

struct DeferEvent
{
	void* loop;
	bool enabled = true;
	pa_defer_event_cb_t callback;
	pa_defer_event_destroy_cb_t destroy = nullptr;
	void* userdata;
	bool freed = false;
};

// The library marks the time of a timer event that is on its own monotonic clock (pa_rtclock_now(), which it uses when
// the system has a high resolution timer) with this bit of tv_usec; a time on the wall clock does not have it
const long kTimevalRtclock = 1 << 30;

// How long until the time of a timer event, in microseconds
long long microsecondsUntil(const struct timeval& when)
{
	if (when.tv_usec & kTimevalRtclock)
	{
		const long long target = (long long)when.tv_sec * 1000000 + (when.tv_usec & ~kTimevalRtclock);
		return target - (long long)pa_rtclock_now();
	}
	struct timeval now;
	gettimeofday(&now, nullptr);
	return (long long)(when.tv_sec - now.tv_sec) * 1000000 + (when.tv_usec - now.tv_usec);
}

pa_io_event_flags_t paFlagsOf(short revents)
{
	int flags = 0;
	if (revents & POLLIN)
		flags |= PA_IO_EVENT_INPUT;
	if (revents & POLLOUT)
		flags |= PA_IO_EVENT_OUTPUT;
	if (revents & POLLERR)
		flags |= PA_IO_EVENT_ERROR;
	if (revents & POLLHUP)
		flags |= PA_IO_EVENT_HANGUP;
	return (pa_io_event_flags_t) flags;
}
}

struct PADispatchMainLoop::Thread
{
	std::mutex mutex;
	std::condition_variable resumed;
	bool suspended = true;
	bool quit = false;
	std::deque<std::function<void()>> tasks;
	std::vector<std::shared_ptr<IOEvent>> ios;
	std::vector<std::shared_ptr<TimeEvent>> timers;
	std::vector<std::shared_ptr<DeferEvent>> defers;
	int wakeup[2] = { -1, -1 };
	std::thread thread;
	std::atomic<std::thread::id> threadId;
	PADispatchMainLoop* loop;

	explicit Thread(PADispatchMainLoop* l) : loop(l)
	{
		threadId = std::thread::id();
		if (pipe(wakeup) == 0)
		{
			for (int fd : wakeup)
			{
				fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) | O_NONBLOCK);
				fcntl(fd, F_SETFD, FD_CLOEXEC);
			}
		}
		thread = std::thread([this] { run(); });
	}

	~Thread()
	{
		{
			std::lock_guard<std::mutex> lock(mutex);
			quit = true;
			suspended = false;
		}
		resumed.notify_all();
		wake();
		thread.join();
		for (int fd : wakeup)
			if (fd >= 0)
				close(fd);
	}

	// Makes the poll of the loop return, so that it looks at what has changed
	void wake()
	{
		const char byte = 0;
		(void)!write(wakeup[1], &byte, 1);
	}

	void setSuspended(bool value)
	{
		{
			std::lock_guard<std::mutex> lock(mutex);
			suspended = value;
		}
		resumed.notify_all();
	}

	void post(std::function<void()> task)
	{
		{
			std::lock_guard<std::mutex> lock(mutex);
			tasks.push_back(std::move(task));
		}
		wake();
	}

	// Calls the destroy callbacks of the events that have been freed (the lock is released for the calls)
	template <typename Event, typename Destroy>
	void reapList(std::unique_lock<std::mutex>& lock, std::vector<std::shared_ptr<Event>>& list, Destroy destroy)
	{
		std::vector<std::shared_ptr<Event>> freed;
		for (auto it = list.begin(); it != list.end();)
		{
			if ((*it)->freed)
			{
				freed.push_back(*it);
				it = list.erase(it);
			}
			else
				++it;
		}
		if (freed.empty())
			return;
		lock.unlock();
		for (const auto& event : freed)
			destroy(event);
		lock.lock();
	}

	void reap(std::unique_lock<std::mutex>& lock)
	{
		pa_mainloop_api* api = loop->getAPI();
		reapList(lock, ios, [api](const std::shared_ptr<IOEvent>& e) {
			if (e->destroy)
				e->destroy(api, reinterpret_cast<pa_io_event*>(e.get()), e->userdata);
		});
		reapList(lock, timers, [api](const std::shared_ptr<TimeEvent>& e) {
			if (e->destroy)
				e->destroy(api, reinterpret_cast<pa_time_event*>(e.get()), e->userdata);
		});
		reapList(lock, defers, [api](const std::shared_ptr<DeferEvent>& e) {
			if (e->destroy)
				e->destroy(api, reinterpret_cast<pa_defer_event*>(e.get()), e->userdata);
		});
	}

	void run()
	{
		pa_mainloop_api* api = loop->getAPI();
		std::unique_lock<std::mutex> lock(mutex);
		threadId = std::this_thread::get_id();

		for (;;)
		{
			resumed.wait(lock, [this] { return !suspended || quit; });

			if (!tasks.empty())
			{
				std::function<void()> task = std::move(tasks.front());
				tasks.pop_front();
				lock.unlock();
				task();
				lock.lock();
				continue;
			}

			reap(lock);
			if (quit)
				break;
			if (suspended)
				continue;

			std::vector<pollfd> fds;
			std::vector<std::shared_ptr<IOEvent>> polled;
			fds.push_back({ wakeup[0], POLLIN, 0 });
			for (const auto& io : ios)
			{
				short events = 0;
				if (io->events & PA_IO_EVENT_INPUT)
					events |= POLLIN;
				if (io->events & PA_IO_EVENT_OUTPUT)
					events |= POLLOUT;
				if (io->freed)
					continue;
				// an event with no interest still reports errors and hangups
				fds.push_back({ io->fd, events, 0 });
				polled.push_back(io);
			}

			int timeoutMs = -1;
			for (const auto& defer : defers)
				if (defer->enabled && !defer->freed)
					timeoutMs = 0;
			for (const auto& timer : timers)
			{
				if (!timer->enabled || timer->freed)
					continue;
				const long long us = microsecondsUntil(timer->when);
				const int ms = us <= 0 ? 0 : int(std::min<long long>((us + 999) / 1000, 60000));
				if (timeoutMs < 0 || ms < timeoutMs)
					timeoutMs = ms;
			}

			lock.unlock();
			const int ready = poll(fds.data(), fds.size(), timeoutMs);
			lock.lock();

			if (ready > 0 && (fds[0].revents & POLLIN))
			{
				char drain[64];
				while (read(wakeup[0], drain, sizeof(drain)) > 0)
					;
			}

			// the I/O events that are ready
			for (size_t i = 0; ready > 0 && i < polled.size(); i++)
			{
				const short revents = fds[i + 1].revents;
				const std::shared_ptr<IOEvent>& io = polled[i];
				if (!revents || io->freed)
					continue;
				// what the event is not interested in, other than errors, is left out
				int flags = paFlagsOf(revents);
				flags &= io->events | PA_IO_EVENT_ERROR | PA_IO_EVENT_HANGUP;
				if (!flags)
					continue;
				lock.unlock();
				io->callback(api, reinterpret_cast<pa_io_event*>(io.get()), io->fd, (pa_io_event_flags_t) flags, io->userdata);
				lock.lock();
			}

			// the timers that are due: they fire once, and are started again by the library
			std::vector<std::shared_ptr<TimeEvent>> timersCopy = timers;
			for (const auto& timer : timersCopy)
			{
				if (!timer->enabled || timer->freed || microsecondsUntil(timer->when) > 0)
					continue;
				timer->enabled = false;
				const struct timeval when = timer->when;
				lock.unlock();
				timer->callback(api, reinterpret_cast<pa_time_event*>(timer.get()), &when, timer->userdata);
				lock.lock();
			}

			std::vector<std::shared_ptr<DeferEvent>> defersCopy = defers;
			for (const auto& defer : defersCopy)
			{
				if (!defer->enabled || defer->freed)
					continue;
				lock.unlock();
				defer->callback(api, reinterpret_cast<pa_defer_event*>(defer.get()), defer->userdata);
				lock.lock();
			}
		}
	}
};

PADispatchMainLoop::PADispatchMainLoop()
{
	// PulseAudio expects the event loop to be suspended while the context is created
	m_thread = new Thread(this);
}

PADispatchMainLoop::~PADispatchMainLoop()
{
	delete m_thread;
}

bool PADispatchMainLoop::onQueue() const
{
	return m_thread->threadId.load() == std::this_thread::get_id();
}

void PADispatchMainLoop::suspend()
{
	if (!m_suspended)
	{
		m_thread->setSuspended(true);
		m_suspended = true;
	}
}

void PADispatchMainLoop::resume()
{
	if (m_suspended)
	{
		m_thread->setSuspended(false);
		m_suspended = false;
	}
}

void PADispatchMainLoop::sync(const std::function<void()>& block)
{
	if (onQueue())
	{
		block();
		return;
	}

	resume();
	std::mutex doneMutex;
	std::condition_variable doneCondition;
	bool done = false;
	m_thread->post([&] {
		block();
		std::lock_guard<std::mutex> lock(doneMutex);
		done = true;
		doneCondition.notify_one();
	});
	std::unique_lock<std::mutex> lock(doneMutex);
	doneCondition.wait(lock, [&] { return done; });
}

void PADispatchMainLoop::async(std::function<void()> block)
{
	resume();
	m_thread->post(std::move(block));
}

void PARunDetached(std::function<void()> function)
{
	std::thread(std::move(function)).detach();
}

pa_mainloop_api* PADispatchMainLoop::getAPI()
{
	if (!m_api.userdata)
	{
		m_api.io_new = io_new;
		m_api.io_enable = io_enable;
		m_api.io_free = io_free;
		m_api.io_set_destroy = io_set_destroy;

		m_api.time_new = time_new;
		m_api.time_restart = time_restart;
		m_api.time_set_destroy = time_set_destroy;
		m_api.time_free = time_free;

		m_api.defer_new = defer_new;
		m_api.defer_set_destroy = defer_set_destroy;
		m_api.defer_enable = defer_enable;
		m_api.defer_free = defer_free;

		m_api.userdata = this;
	}

	return &m_api;
}

pa_io_event* PADispatchMainLoop::io_new(pa_mainloop_api* a, int fd, pa_io_event_flags_t events, pa_io_event_cb_t cb, void* userdata)
{
	PADispatchMainLoop* self = static_cast<PADispatchMainLoop*>(a->userdata);
	auto io = std::make_shared<IOEvent>();
	io->loop = self->m_thread;
	io->fd = fd;
	io->events = events;
	io->callback = cb;
	io->userdata = userdata;
	{
		std::lock_guard<std::mutex> lock(self->m_thread->mutex);
		self->m_thread->ios.push_back(io);
	}
	self->m_thread->wake();
	return reinterpret_cast<pa_io_event*>(io.get());
}

void PADispatchMainLoop::io_enable(pa_io_event* e, pa_io_event_flags_t events)
{
	IOEvent* io = reinterpret_cast<IOEvent*>(e);
	Thread* t = static_cast<Thread*>(io->loop);
	{
		std::lock_guard<std::mutex> lock(t->mutex);
		io->events = events;
	}
	t->wake();
}

void PADispatchMainLoop::io_free(pa_io_event* e)
{
	IOEvent* io = reinterpret_cast<IOEvent*>(e);
	Thread* t = static_cast<Thread*>(io->loop);
	{
		std::lock_guard<std::mutex> lock(t->mutex);
		io->freed = true;
	}
	t->wake();
}

void PADispatchMainLoop::io_set_destroy(pa_io_event* e, pa_io_event_destroy_cb_t cb)
{
	IOEvent* io = reinterpret_cast<IOEvent*>(e);
	Thread* t = static_cast<Thread*>(io->loop);
	std::lock_guard<std::mutex> lock(t->mutex);
	io->destroy = cb;
}

pa_time_event* PADispatchMainLoop::time_new(pa_mainloop_api* a, const struct timeval* tv, pa_time_event_cb_t cb, void* userdata)
{
	PADispatchMainLoop* self = static_cast<PADispatchMainLoop*>(a->userdata);
	auto timer = std::make_shared<TimeEvent>();
	timer->loop = self->m_thread;
	timer->enabled = tv != nullptr;
	timer->when = tv ? *tv : timeval();
	timer->callback = cb;
	timer->userdata = userdata;
	{
		std::lock_guard<std::mutex> lock(self->m_thread->mutex);
		self->m_thread->timers.push_back(timer);
	}
	self->m_thread->wake();
	return reinterpret_cast<pa_time_event*>(timer.get());
}

void PADispatchMainLoop::time_restart(pa_time_event* e, const struct timeval* tv)
{
	TimeEvent* timer = reinterpret_cast<TimeEvent*>(e);
	Thread* t = static_cast<Thread*>(timer->loop);
	{
		std::lock_guard<std::mutex> lock(t->mutex);
		timer->enabled = tv != nullptr;
		if (tv)
			timer->when = *tv;
	}
	t->wake();
}

void PADispatchMainLoop::time_set_destroy(pa_time_event* e, pa_time_event_destroy_cb_t cb)
{
	TimeEvent* timer = reinterpret_cast<TimeEvent*>(e);
	Thread* t = static_cast<Thread*>(timer->loop);
	std::lock_guard<std::mutex> lock(t->mutex);
	timer->destroy = cb;
}

void PADispatchMainLoop::time_free(pa_time_event* e)
{
	TimeEvent* timer = reinterpret_cast<TimeEvent*>(e);
	Thread* t = static_cast<Thread*>(timer->loop);
	{
		std::lock_guard<std::mutex> lock(t->mutex);
		timer->freed = true;
	}
	t->wake();
}

pa_defer_event* PADispatchMainLoop::defer_new(pa_mainloop_api* a, pa_defer_event_cb_t cb, void* userdata)
{
	PADispatchMainLoop* self = static_cast<PADispatchMainLoop*>(a->userdata);
	auto defer = std::make_shared<DeferEvent>();
	defer->loop = self->m_thread;
	defer->callback = cb;
	defer->userdata = userdata;
	{
		std::lock_guard<std::mutex> lock(self->m_thread->mutex);
		self->m_thread->defers.push_back(defer);
	}
	self->m_thread->wake();
	return reinterpret_cast<pa_defer_event*>(defer.get());
}

void PADispatchMainLoop::defer_set_destroy(pa_defer_event* e, pa_defer_event_destroy_cb_t cb)
{
	DeferEvent* defer = reinterpret_cast<DeferEvent*>(e);
	Thread* t = static_cast<Thread*>(defer->loop);
	std::lock_guard<std::mutex> lock(t->mutex);
	defer->destroy = cb;
}

void PADispatchMainLoop::defer_enable(pa_defer_event* e, int b)
{
	DeferEvent* defer = reinterpret_cast<DeferEvent*>(e);
	Thread* t = static_cast<Thread*>(defer->loop);
	{
		std::lock_guard<std::mutex> lock(t->mutex);
		defer->enabled = b != 0;
	}
	t->wake();
}

void PADispatchMainLoop::defer_free(pa_defer_event* e)
{
	DeferEvent* defer = reinterpret_cast<DeferEvent*>(e);
	Thread* t = static_cast<Thread*>(defer->loop);
	{
		std::lock_guard<std::mutex> lock(t->mutex);
		defer->freed = true;
		defer->enabled = false;
	}
	t->wake();
}

#endif /* __ppc__ */
