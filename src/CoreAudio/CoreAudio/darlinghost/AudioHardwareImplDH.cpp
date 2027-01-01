// SPDX-License-Identifier: GPL-3.0-only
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
	bool connected = false, gone = false, haveFmt = false, offscreen = false, dead = false;
	uint32_t conn = 0;
	pid_t pid = 0;
	DHFormat fmt;
	Clock::time_point nextTry;
	std::atomic<int> jobs{0};
};
Link &link() { static Link *l = new Link; return *l; } // never destroyed: detached jobs may run at exit

}

DHTuning &DHGetTuning() { static DHTuning *t = new DHTuning; return *t; }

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

// The lowest ring that the provider will grant, a request that cannot fail, for the probe.
static bool probe(uint32_t conn, DHFormat *out, int32_t *why)
{
	dh_audio_desc d = {};
	d.channels = 2;
	d.format = kDHFormat;
	d.ring_frames = 256;
	uint32_t ch = 0;
	*why = DHOpen(conn, &d, &ch);
	if (*why != DH_OK)
		return false;
	DHGetApi().close(conn, ch);
	if (d.rate_hz < 8000 || d.rate_hz > 384000) // the provider's words are input
	{
		*why = DH_E_PROVIDER;
		return false;
	}
	out->rate = d.rate_hz;
	out->period = d.period_frames;
	out->latencyUs = d.latency_us;
	return true;
}

DHLink DHEnsure(DHHandle *h)
{
	Link &l = link();
	auto ready = [&](DHLink *r) {
		std::lock_guard<std::mutex> g(l.mu);
		if (l.connected && getpid() != l.pid)
			return *r = kDHChild, true; // no dh_ call in a forked child: its port names can belong to other ports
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
		std::lock_guard<std::mutex> g(l.mu);
		if (rc == DH_E_PROVIDER_GONE)
			l.gone = true;
		l.nextTry = Clock::now() + std::chrono::milliseconds(DHGetTuning().retryMs);
		return l.gone ? kDHGone : kDHNone;
	};
	if (!l.connected)
	{
		uint32_t conn = 0, mode = 0;
		int32_t rc = api.connect(&conn, &mode);
		if (rc != DH_OK)
			return fail(rc);
		std::lock_guard<std::mutex> g(l.mu);
		l.conn = conn; l.offscreen = (mode & DH_MODE_OFFSCREEN) != 0; l.pid = getpid(); l.connected = true;
	}
	DHFormat fmt;
	int32_t why = 0;
	if (!probe(l.conn, &fmt, &why))
		return fail(why);
	std::lock_guard<std::mutex> g(l.mu);
	l.fmt = fmt; l.haveFmt = true; l.dead = false;
	h->conn = l.conn; h->offscreen = l.offscreen; h->fmt = fmt;
	return kDHReady;
}

bool DHMarkGone()
{
	Link &l = link();
	std::lock_guard<std::mutex> g(l.mu);
	bool first = !l.gone;
	l.gone = true;
	return first;
}

bool DHForked()
{
	Link &l = link();
	std::lock_guard<std::mutex> g(l.mu);
	return l.connected && getpid() != l.pid;
}

bool DHMarkDead()
{
	Link &l = link();
	std::lock_guard<std::mutex> g(l.mu);
	bool first = !l.dead && !l.gone;
	l.dead = true;
	l.haveFmt = false;
	l.nextTry = Clock::now() + std::chrono::milliseconds(DHGetTuning().retryMs);
	return first;
}

void DHSetFormat(const DHFormat &fmt)
{
	Link &l = link();
	std::lock_guard<std::mutex> g(l.mu);
	l.fmt = fmt;
}

void DHDetach(std::function<void()> job)
{
	Link &l = link();
	l.jobs++;
	try { std::thread([job, &l] { job(); l.jobs--; }).detach(); }
	catch (...) { l.jobs--; job(); } // no thread to be had: run it here, with whatever the caller holds
}

void DHResetForTest()
{
	Link &l = link();
	std::lock_guard<std::mutex> g(l.mu);
	l.connected = l.gone = l.haveFmt = l.offscreen = l.dead = false;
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
