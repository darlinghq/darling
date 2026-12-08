/*
This file is part of Darling.

Copyright (C) 2020 Lubos Dolezel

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

#ifndef PAGCDMAINLOOP_H
#define PAGCDMAINLOOP_H
#include <functional>
#include <pulse/pulseaudio.h>
#ifndef __ppc__
#include <dispatch/dispatch.h>
#endif

// The main loop that PulseAudio's client library runs on, as an event loop on a thread of its own that tasks are posted
// to. PulseAudio expects a loop that is not running until the context has been set up (see resume()). With libdispatch
// (every slice but ppc) it is a serial queue; Mac OS X 10.5 on PowerPC has none, so there it is a thread that polls
// for the events (PAThreadMainLoop.cpp).
class PADispatchMainLoop
{
public:
	PADispatchMainLoop();
	~PADispatchMainLoop();

	void suspend();
	void resume();
	// Runs the function on the loop and waits for it (directly, if already on the loop)
	void sync(const std::function<void()>& block);
	void async(std::function<void()> block);
	
	pa_mainloop_api* getAPI();
	bool onQueue() const;
private:
	static pa_io_event* io_new(pa_mainloop_api *a, int fd, pa_io_event_flags_t events, pa_io_event_cb_t cb, void *userdata);
	static void io_enable(pa_io_event *e, pa_io_event_flags_t events);
	static void	io_free(pa_io_event *e);
	static void	io_set_destroy(pa_io_event *e, pa_io_event_destroy_cb_t cb);

	static pa_time_event *time_new(pa_mainloop_api *a, const struct timeval *tv, pa_time_event_cb_t cb, void *userdata);
	static void	time_restart(pa_time_event *e, const struct timeval *tv);
	static void time_set_destroy(pa_time_event *e, pa_time_event_destroy_cb_t cb);
	static void	time_free(pa_time_event *e);

	static pa_defer_event *defer_new(pa_mainloop_api *a, pa_defer_event_cb_t cb, void *userdata);
	static void	defer_set_destroy(pa_defer_event *e, pa_defer_event_destroy_cb_t cb);
	static void defer_enable(pa_defer_event *e, int b);
	static void	defer_free(pa_defer_event *e);
private:
#ifndef __ppc__
	static void defer_event_fire(void* context);
	dispatch_queue_t m_queue;
	dispatch_group_t m_sources;
#else
	struct Thread;
	Thread* m_thread;
#endif
	pa_mainloop_api m_api = {0};
	bool m_suspended = true;
};

#endif
