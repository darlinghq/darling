// SPDX-License-Identifier: GPL-3.0-only
// A scripted provider behind the five dh_audio calls, written from the contract in darlinghost.h and the invariant of dh_aeng_clock
// (consumed <= frames; frames - consumed is the silence played before that frame; the pair is that of the START of the device block),
// not from what the backend expects. A consumer thread plays a period every period of real time; offscreen, nothing plays until pull().
#pragma once
#include <unistd.h>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <map>
#include <mach/mach_time.h>
#include <mutex>
#include <thread>
#include "DHApi.h"
#include "AudioHardwareImplDH.h"

struct Fake
{
	struct Chan { uint32_t channels = 2, ring = 0, period = 0, rate = 0; uint64_t written = 0, consumed = 0, devFrames = 0, ticks = 0, pubFrames = 0, pubConsumed = 0; bool open = true, cut = false; std::chrono::steady_clock::time_point closedAt; std::vector<float> data; };
	std::mutex mu;
	std::condition_variable cv;
	std::map<uint32_t, Chan> ch;
	uint32_t nextCh = 1, latencyUs = 20000;
	// what a test changes while the backend's threads run
	std::atomic<uint32_t> rate{48000}, period{480}, mode{0};
	std::atomic<int32_t> connectRc{DH_OK}, stickyWrite{DH_OK}, stickyClock{DH_OK};
	std::atomic<uint64_t> jitterTicks{0}; // every other answer of the clock call has its ticks this many host ticks early (a provider whose clock jitters)
	std::deque<uint32_t> rateScript;      // the rate of the next opens, then the model's
	std::atomic<int> openDelayMs{0}, clockDelayMs{0}, closeDelayMs{0};
	// "Not answering", as the client library reports it: the first request that runs into its limit takes silentFirstMs and is DH_E_TIMEOUT, every
	// later one is DH_E_TIMEOUT at once, until `silent` is set false again (the provider answers a ping).
	std::atomic<int> connectDelayMs{0}, connectEntered{0}; // entered: counted before the delay
	std::atomic<bool> silent{false}, silentFirstDone{false};
	std::atomic<int> silentFirstMs{300};
	bool stalled(int32_t *rc)
	{
		if (!silent) return false;
		if (!silentFirstDone.exchange(true)) std::this_thread::sleep_for(std::chrono::milliseconds(silentFirstMs));
		*rc = DH_E_TIMEOUT;
		return true;
	} // a slow open, a slow clock call (no lock held while it sleeps)
	std::atomic<bool> haveGetDevice{false}, noDevice{false}; // the provider has dh_audio_get_device; the default device is not there
	std::atomic<uint32_t> deviceGen{1};
	std::atomic<bool> gone{false}, partialOk{false}, autoPlay{true}, record{false}, overCount{false}, starve{false};
	const pid_t owner = getpid(); // a call from a forked child is a defect of the backend
	std::deque<int32_t> openScript, writeScript, clockScript; // the next results, then the model
	std::atomic<int> throwAtOpen{0}; // the open with this number (counted from 1) throws std::bad_alloc; if reuseOnThrow, a channel that is not ours has by then taken the number that was closed last
	std::atomic<bool> reuseOnThrow{false};
	std::map<uint32_t, int> closedN; uint32_t lastClosed = 0; // how often each number was closed, and the last one that was
	std::atomic<int> getDevices{0}, connects{0}, opens{0}, closes{0}, writes{0}, clocks{0};
	std::atomic<bool> quit{false};
	std::thread player;
	mach_timebase_info_data_t tb{};
	// A gap of the device (its unit restarted: the frames do not count on, the ticks do) and stamps that lie ahead of now (the time the block will play).
	std::atomic<uint32_t> clockDelayOnly{0}; // the clock delay holds this channel only (0: all)
	std::atomic<bool> gap{false};
	std::atomic<uint64_t> aheadUs{0};
	std::atomic<uint64_t> lateNs{0}; // how late the block being made is (play)

	Fake() { mach_timebase_info(&tb); player = std::thread([this] { play(); }); }
	~Fake() { quit = true; cv.notify_all(); player.join(); }

	static uint32_t pow2(uint32_t n) { uint32_t p = 256; while (p < n) p <<= 1; return p; }
	uint32_t live() { uint32_t n = 0; for (auto &c : ch) if (c.second.open || std::chrono::steady_clock::now() < c.second.closedAt + std::chrono::milliseconds(20)) n++; return n; }

	void script(std::deque<int32_t> &q, int32_t rc) { std::lock_guard<std::mutex> g(mu); q.push_back(rc); }
	void own() { if (getpid() != owner) _exit(99); }
	int32_t connect(uint32_t *conn, uint32_t *m)
	{
		connectEntered++;
		if (connectDelayMs) std::this_thread::sleep_for(std::chrono::milliseconds(connectDelayMs));
		{ int32_t srx; if (stalled(&srx)) return srx; }
		own();
		connects++;
		std::lock_guard<std::mutex> g(mu);
		if (connectRc != DH_OK) return connectRc;
		*conn = 7; *m = mode;
		return DH_OK;
	}
	int32_t open(uint32_t conn, dh_audio_desc *d, uint32_t *c)
	{
		{ int32_t srx; if (stalled(&srx)) return srx; }
		own();
		opens++;
		if (throwAtOpen && opens == throwAtOpen)
		{
			{ std::lock_guard<std::mutex> g(mu); if (reuseOnThrow && lastClosed) { Chan o; o.rate = rate; o.period = period; o.ring = 256; ch[lastClosed] = std::move(o); } }
			throw std::bad_alloc();
		}
		if (openDelayMs) std::this_thread::sleep_for(std::chrono::milliseconds(openDelayMs));
		std::lock_guard<std::mutex> g(mu);
		if (!openScript.empty()) { int32_t rc = openScript.front(); openScript.pop_front(); if (rc) return rc; }
		if (gone) return DH_E_PROVIDER_GONE;
		if (conn != 7) return DH_E_HANDLE;
		if (d->flags || !d->channels || d->channels > 8 || d->ring_frames < 256 || d->ring_frames > (1u << 20)) return DH_E_INVAL;
		if (d->channels > 2 || d->format < DH_AFMT_S16LE || d->format > DH_AFMT_F32BE) return DH_E_UNSUPPORTED;
		if (live() >= 32) return DH_E_LIMIT;
		Chan n; n.channels = d->channels; n.ring = pow2(d->ring_frames); n.period = period; n.rate = rate;
		n.data.reserve(1 << 16);
		if (!rateScript.empty()) { n.rate = rateScript.front(); rateScript.pop_front(); }
		d->ring_frames = n.ring; d->rate_hz = n.rate; d->period_frames = period;
		d->latency_us += latencyUs; // the target plus the device and the stream
		*c = nextCh++;
		ch[*c] = std::move(n);
		return DH_OK;
	}
	int32_t getDevice(uint32_t conn, DHApiDeviceInfo *o)
	{
		own();
		getDevices++;
		{ int32_t srx; if (stalled(&srx)) return srx; }
		std::lock_guard<std::mutex> g(mu);
		if (gone) return DH_E_PROVIDER_GONE;
		if (conn != 7) return DH_E_HANDLE;
		*o = {};
		// no device: flags 0 (a hostile provider may leave the other fields as they were)
		o->flags = noDevice ? 0 : DHA_DEVICE_PRESENT; o->rate_hz = rate; o->period_frames = period; o->latency_frames = uint32_t(uint64_t(latencyUs) * rate / 1000000u);
		o->generation = deviceGen;
		return DH_OK;
	}
	int32_t write(uint32_t, uint32_t c, const void *buf, uint32_t bytes, uint32_t timeout_us, uint32_t *done)
	{
		own();
		writes++;
		std::unique_lock<std::mutex> g(mu);
		*done = 0;
		if (starve) { g.unlock(); std::this_thread::sleep_for(std::chrono::milliseconds(2)); return DH_E_TIMEOUT; }
		if (!writeScript.empty()) { int32_t rc = writeScript.front(); writeScript.pop_front(); if (rc) return rc; }
		if (stickyWrite) return stickyWrite;
		if (gone) return DH_E_PROVIDER_GONE;
		auto it = ch.find(c);
		if (it == ch.end() || !it->second.open) return DH_E_HANDLE;
		if (it->second.cut) return DH_E_DISCONNECTED;
		const uint32_t frames = bytes / (it->second.channels * 4);
		const auto until = std::chrono::steady_clock::now() + std::chrono::microseconds(timeout_us == DH_WAIT_FOREVER ? 60000000u : timeout_us);
		for (;;)
		{
			Chan &k = it->second;
			const uint32_t space = k.ring - uint32_t(k.written - k.consumed), take = std::min(space, frames - *done);
			if (take)
			{
				if (record) { const float *f = static_cast<const float*>(buf) + size_t(*done) * k.channels; k.data.insert(k.data.end(), f, f + size_t(take) * k.channels); }
				k.written += take; *done += take;
			}
			if (overCount) { *done += 5; return DH_OK; }
			if (*done == frames) return DH_OK;
			if (partialOk && *done) return DH_OK;
			if (cv.wait_until(g, until) == std::cv_status::timeout) return DH_E_TIMEOUT;
			if (gone) return DH_E_PROVIDER_GONE;
			it = ch.find(c);
			if (it == ch.end() || !it->second.open) return DH_E_HANDLE;
			if (it->second.cut) return DH_E_DISCONNECTED;
		}
	}
	int32_t clock(uint32_t, uint32_t c, dh_audio_clock_t *o)
	{
		own();
		clocks++;
		if (clockDelayMs && (!clockDelayOnly || clockDelayOnly == c)) std::this_thread::sleep_for(std::chrono::milliseconds(clockDelayMs));
		std::lock_guard<std::mutex> g(mu);
		if (!clockScript.empty()) { int32_t rc = clockScript.front(); clockScript.pop_front(); if (rc) return rc; }
		if (stickyClock) return stickyClock;
		if (gone) return DH_E_PROVIDER_GONE;
		auto it = ch.find(c);
		if (it == ch.end() || !it->second.open) return DH_E_HANDLE;
		if (it->second.cut) return DH_E_DISCONNECTED;
		const Chan &k = it->second;
		*o = {};
		dh_set_u64(&o->ticks_lo, &o->ticks_hi, k.ticks && jitterTicks && (clocks & 1) ? k.ticks - jitterTicks : k.ticks); // every other answer is early
		dh_set_u64(&o->frames_lo, &o->frames_hi, k.pubFrames);
		dh_set_u64(&o->consumed_lo, &o->consumed_hi, k.pubConsumed);
		o->rate_hz = k.rate; o->period_frames = k.period; o->latency_frames = uint32_t(uint64_t(latencyUs) * k.rate / 1000000u);
		o->timebase_numer = (mode & DH_MODE_OFFSCREEN) ? 1 : tb.numer; o->timebase_denom = (mode & DH_MODE_OFFSCREEN) ? 1 : tb.denom;
		return DH_OK;
	}
	int32_t close(uint32_t, uint32_t c)
	{
		own();
		{ int32_t srx; if (stalled(&srx)) return srx; }
		if (closeDelayMs) std::this_thread::sleep_for(std::chrono::milliseconds(closeDelayMs));
		closes++;
		std::lock_guard<std::mutex> g(mu);
		auto it = ch.find(c);
		if (it == ch.end() || !it->second.open) return DH_E_HANDLE;
		it->second.open = false; it->second.closedAt = std::chrono::steady_clock::now();
		closedN[c]++; lastClosed = c;
		cv.notify_all();
		return DH_OK;
	}
	// One device block: publish (T, F, K) of its START, then take what the ring has; silence pads the rest.
	void block(Chan &k)
	{
		k.ticks = mach_absolute_time() - uint64_t(lateNs) * tb.denom / tb.numer + uint64_t(aheadUs) * 1000u * tb.denom / tb.numer; k.pubFrames = k.devFrames; k.pubConsumed = k.consumed;
		if (!gap) { k.consumed += std::min<uint32_t>(uint32_t(k.written - k.consumed), k.period); k.devFrames += k.period; } // a gap: nothing is counted or taken, the ticks go on
	}
	void play()
	{
		// Paced by an absolute schedule, not by a sleep after each block: on a loaded machine the device keeps its true rate (a sleep of one
		// period after each block made it up to 30 % slow), and a late block is followed by the next one at once.
		auto next = std::chrono::steady_clock::now();
		while (!quit)
		{
			uint32_t p, r;
			{ std::lock_guard<std::mutex> g(mu); p = period; r = rate; } // a test changes them under mu
			if (!p || !r) { std::this_thread::sleep_for(std::chrono::milliseconds(1)); next = std::chrono::steady_clock::now(); continue; }
			next += std::chrono::microseconds(uint64_t(p) * 1000000u / r);
			std::this_thread::sleep_until(next);
			std::lock_guard<std::mutex> g(mu);
			lateNs = uint64_t(std::max<int64_t>(0, std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - next).count())); // the block is stamped when it was due
			if (!autoPlay || (mode & DH_MODE_OFFSCREEN)) continue;
			for (auto &c : ch) if (c.second.open) block(c.second);
			cv.notify_all();
		}
	}
	// Offscreen: advance the virtual clock by n frames; the pair is that of the END of the pull.
	uint32_t pull(uint32_t c, uint32_t n)
	{
		std::lock_guard<std::mutex> g(mu);
		Chan &k = ch[c];
		const uint32_t take = std::min<uint32_t>(n, uint32_t(k.written - k.consumed));
		k.consumed += take; k.devFrames += n;
		k.pubFrames = k.devFrames; k.pubConsumed = k.consumed; k.ticks = k.rate ? k.devFrames * 1000000000ull / k.rate : 0; // a scripted rate may be 0
		cv.notify_all();
		return take;
	}
	void cut(uint32_t c) { std::lock_guard<std::mutex> g(mu); ch[c].cut = true; cv.notify_all(); }
	void goneNow() { std::lock_guard<std::mutex> g(mu); gone = true; cv.notify_all(); }
};
