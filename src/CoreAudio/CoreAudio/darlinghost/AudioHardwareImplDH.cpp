// SPDX-License-Identifier: GPL-3.0-only
#include <system_error>
#include <vector>
#include "AudioHardwareStreamDH.h"
#include "AudioHardwareImplDH.h"
#include <CarbonCore/MacErrors.h>
#include <algorithm>
#include <chrono>
#include <cstring>
#include <thread>
#include <unistd.h>

using Clock = std::chrono::steady_clock;

namespace {
struct Link
{
	std::mutex mu;      // the state below; never held across a dh_ call
	std::mutex probeMu; // one thread probes at a time; the others wait for its answer
	bool connected = false, gone = false, haveFmt = false, offscreen = false, dead = false, everFmt = false, returned = false;
	uint32_t gen = 0; // counted here while the provider cannot tell a change of device itself (no get_device)
	uint32_t conn = 0;
	pid_t pid = 0;
	std::atomic<pid_t> atomPid{0}; // pid of the connecting process, 0 when none: read with no lock, because a fork can leave mu locked in the child
	DHFormat fmt;
	Clock::time_point nextTry;
	std::atomic<int> jobs{0};
};
Link &link() { static Link *l = new Link; return *l; } // never destroyed: detached jobs may run at exit

}

DHTuning &DHGetTuning() { static DHTuning *t = new DHTuning; return *t; }
#ifdef DH_TEST_HOOKS
DHHooks &DHGetHooks() { static DHHooks *h = new DHHooks; return *h; }
#endif

int32_t DHOpen(uint32_t conn, dh_audio_desc *d, uint32_t *ch)
{
	const auto end = Clock::now() + std::chrono::milliseconds(DHGetTuning().limitRetryMs);
	for (;;)
	{
		dh_audio_desc copy = *d;
		int32_t rc = DHGetApi().open(conn, &copy, ch);
		if (rc == DH_OK)
			*d = copy;
		if (rc != DH_E_LIMIT || Clock::now() >= end)
			return rc;
		std::this_thread::sleep_for(std::chrono::milliseconds(2));
	}
}

// The one function that asks the provider what the default device is: rate, period, latency (device plus stream, no target) and a
// generation that changes with the device, its rate or its coming and going. With dh_audio_get_device it is one cheap call; without it
// a channel of the lowest ring is opened and closed, and the generation is counted by the caller.
static bool probe(uint32_t conn, DHFormat *out, int32_t *why)
{
	const DHApi &api = DHGetApi();
	uint32_t rate, period, latencyFrames, generation = 0;
	if (api.get_device)
	{
		DHApiDeviceInfo i = {};
		*why = api.get_device(conn, &i);
		if (*why != DH_OK)
			return false;
		if (!(i.flags & DHA_DEVICE_PRESENT)) // no device: the provider says so with DH_OK
		{ *why = DH_E_PROVIDER; return false; }
		rate = i.rate_hz; period = i.period_frames; latencyFrames = i.latency_frames; generation = i.generation;
	}
	else
	{
		dh_audio_desc d = {};
		d.channels = 2;
		d.format = kDHFormat;
		d.ring_frames = 256;
		uint32_t ch = 0;
		*why = DHOpen(conn, &d, &ch);
		if (*why != DH_OK)
			return false;
		api.close(conn, ch);
		rate = d.rate_hz; period = d.period_frames; // no target was asked for: latency_us is the device's and the stream's
		latencyFrames = uint32_t(std::min<uint64_t>(uint64_t(d.latency_us) * d.rate_hz / 1000000u, UINT32_MAX));
	}
	if (rate < 8000 || rate > 384000) // the provider's words are input
	{
		*why = DH_E_PROVIDER;
		return false;
	}
	out->rate = rate; out->period = period; out->latencyFrames = latencyFrames; out->generation = generation;
	return true;
}

DHLink DHEnsure(DHHandle *h)
{
	Link &l = link();
	auto ready = [&](DHLink *r) {
		if (DHForked())
			return *r = kDHChild, true; // no dh_ call in a forked child: its port names can belong to other ports; and no lock either
		std::lock_guard<std::mutex> g(l.mu);
		if (l.gone)
			return *r = kDHGone, true;
		if (l.connected && l.haveFmt && !l.dead)
		{
			h->conn = l.conn; h->offscreen = l.offscreen; h->fmt = l.fmt;
			return *r = kDHReady, true;
		}
		if (Clock::now() < l.nextTry)
			return *r = kDHNone, true;
		return false;
	};
	DHLink r;
	if (ready(&r))
		return r;
	std::lock_guard<std::mutex> probing(l.probeMu);
	if (ready(&r))
		return r;

	const DHApi &api = DHGetApi();
	auto fail = [&](int32_t rc) {
		// The one place that decides that the device or the provider is lost (DHMarkLost): a probe that fails says so like an open does.
		// Before the device was ever there nothing is announced; after, the loss is, once.
		bool announce = false;
		if (rc == DH_E_PROVIDER_GONE || rc == DH_E_PROVIDER)
			announce = DHMarkLost(rc, true);
		DHLink result;
		{
			std::lock_guard<std::mutex> g(l.mu);
			l.nextTry = Clock::now() + std::chrono::milliseconds(DHGetTuning().retryMs);
			result = l.gone ? kDHGone : kDHNone;
		}
		if (announce) // after the lock: with no thread to be had the announcement runs here, and a listener reads a property (l.mu)
			DHDetach(DHAnnounceChange);
		return result;
	};
	if (!l.connected)
	{
		uint32_t conn = 0, mode = 0;
		l.atomPid = getpid(); // before the connect: a child forked meanwhile must not wait for a probe of its parent
		int32_t rc = api.connect(&conn, &mode);
		if (rc != DH_OK)
			return fail(rc);
		std::lock_guard<std::mutex> g(l.mu);
		l.conn = conn; l.offscreen = (mode & DH_MODE_OFFSCREEN) != 0; l.pid = getpid(); l.atomPid = l.pid; l.connected = true;
	}
	DHFormat fmt;
	int32_t why = 0;
	if (!probe(l.conn, &fmt, &why))
		return fail(why);
	std::lock_guard<std::mutex> g(l.mu);
	if (!api.get_device)
	{
		if (!l.everFmt || l.dead || fmt.rate != l.fmt.rate || fmt.period != l.fmt.period || fmt.latencyFrames != l.fmt.latencyFrames)
			l.gen++;
		fmt.generation = l.gen;
	}
	if (l.dead)
		l.returned = true; // the device is back: somebody announces it, once
	l.fmt = fmt; l.haveFmt = true; l.dead = false; l.everFmt = true;
	h->conn = l.conn; h->offscreen = l.offscreen; h->fmt = fmt;
	return kDHReady;
}

bool DHMarkGone() { return DHMarkLost(DH_E_PROVIDER_GONE, false); }

bool DHForked()
{
	const pid_t p = link().atomPid.load(); // no lock: in a child, a thread of the parent may have held it at the fork
	return p && getpid() != p;
}

// The provider is gone for good (DH_E_PROVIDER_GONE), or has no device any more (DH_E_PROVIDER). True for the first caller only, which
// announces it. A device that was never there is not announced when the caller says so (everFmt is false until it was seen once).
bool DHMarkLost(int32_t rc, bool needSeen)
{
	Link &l = link();
	std::lock_guard<std::mutex> g(l.mu);
	const bool tell = !needSeen || l.everFmt;
	if (rc == DH_E_PROVIDER_GONE)
	{
		const bool first = !l.gone;
		l.gone = true;
		return first && tell;
	}
	if (!tell)
		return false; // a device that was never there is not lost, so its coming is not a return
	const bool first = !l.dead && !l.gone;
	l.dead = true;
	l.haveFmt = false;
	l.nextTry = Clock::now() + std::chrono::milliseconds(DHGetTuning().retryMs);
	return first;
}

bool DHMarkDead() { return DHMarkLost(DH_E_PROVIDER, false); }

void DHStale()
{
	Link &l = link();
	std::lock_guard<std::mutex> g(l.mu);
	l.haveFmt = false;
	l.nextTry = Clock::time_point();
}

bool DHTakeReturn()
{
	Link &l = link();
	std::lock_guard<std::mutex> g(l.mu);
	const bool r = l.returned;
	l.returned = false;
	return r;
}

// Jobs that could not get a thread and must not run on an IOProc's thread (they free the stream that this thread runs): they wait here
// for the next call of the backend from a thread that is no IOProc.
// Never destroyed: a thread that asks for the time while the process is in exit() must not meet a destroyed mutex.
static std::mutex &g_deferMu = *new std::mutex;
static std::vector<std::function<void()>> &g_deferred = *new std::vector<std::function<void()>>;

void DHRunDeferred()
{
	if (AudioHardwareStreamDH::inIOThread())
		return;
	std::vector<std::function<void()>> jobs;
	{ std::lock_guard<std::mutex> g(g_deferMu); jobs.swap(g_deferred); }
	for (auto &j : jobs)
	{
		try { j(); }
		catch (...) {} // a job's own failure is nobody's to hear here
	}
}

size_t DHDeferredPending() { std::lock_guard<std::mutex> g(g_deferMu); return g_deferred.size(); } // for the tests

void DHDetach(std::function<void()> job)
{
	Link &l = link();
	l.jobs++;
	try
	{
#ifdef DH_TEST_HOOKS
		if (DHGetHooks().failDetach)
			throw std::system_error(std::make_error_code(std::errc::resource_unavailable_try_again));
#endif
		std::thread([job, &l] { job(); l.jobs--; }).detach();
	}
	catch (...)
	{
		if (AudioHardwareStreamDH::inIOThread()) // defer guard
		{	// running it here would free the stream on its own thread: std::terminate
			std::lock_guard<std::mutex> g(g_deferMu);
			g_deferred.push_back([job, &l] { job(); l.jobs--; });
		}
		else
		{ l.jobs--; job(); } // no thread to be had: run it here, with whatever the caller holds
	}
}

// Closes a channel so that the caller does not wait for a provider that does not answer: the close runs on a thread of its own, and the
// caller waits for it a moment (it is normally quick, and a stop that has returned has then closed its channel). A stop takes effect
// here, at once, whatever the provider does; the late answer of the close is nobody's business.
void DHCloseBounded(uint32_t conn, uint32_t ch)
{
	struct St { std::mutex mu; std::condition_variable cv; bool done = false; };
	auto st = std::make_shared<St>();
	DHDetach([st, conn, ch] {
		DHGetApi().close(conn, ch);
		std::lock_guard<std::mutex> g(st->mu);
		st->done = true; st->cv.notify_all();
	});
	std::unique_lock<std::mutex> g(st->mu);
	st->cv.wait_for(g, std::chrono::milliseconds(50), [&] { return st->done; });
}

// A read may be answered with what was known last when the provider does not answer (DH_E_TIMEOUT); a set, a start or a create may not.
bool DHLastKnown(DHHandle *h)
{
	if (DHForked())
		return false;
	Link &l = link();
	std::lock_guard<std::mutex> g(l.mu);
	if (!l.connected || !l.everFmt || l.dead || l.gone)
		return false;
	h->conn = l.conn; h->offscreen = l.offscreen; h->fmt = l.fmt;
	return true;
}

void DHResetForTest()
{
	Link &l = link();
	std::lock_guard<std::mutex> g(l.mu);
	l.atomPid = 0;
	l.connected = l.gone = l.haveFmt = l.offscreen = l.dead = l.everFmt = l.returned = false;
	l.gen = 0;
	l.nextTry = Clock::time_point();
}

void DHDrain()
{
	while (link().jobs.load())
		std::this_thread::sleep_for(std::chrono::milliseconds(1));
}

OSStatus DHStatus(int32_t rc)
{
	switch (rc)
	{
		case DH_OK: return noErr;
		case DH_E_PROVIDER_GONE: case DH_E_DISCONNECTED: case DH_E_HANDLE: case DH_E_PROVIDER: return kAudioHardwareBadDeviceError;
		case DH_E_INVAL: case DH_E_UNSUPPORTED: case DH_E_TOO_BIG: return kAudioDeviceUnsupportedFormatError;
		case DH_E_LIMIT: case DH_E_TIMEOUT: return kAudioHardwareNotRunningError;
		default: return kAudioHardwareUnspecifiedError;
	}
}
