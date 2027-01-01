// SPDX-License-Identifier: GPL-3.0-only
// The time of the device: what getCurrentTime, translateTime and getNearestStartTime say, before, while and offscreen.
#include "dhb_io.h"
#include <functional>
#include <cmath>
#include <mach/mach_time.h>

static AudioDeviceIOProcID mk(World &w, Io &io)
{
	AudioDeviceIOProcID id = nullptr;
	w.dev()->createIOProcID(Io::proc, &io, &id);
	return id;
}

static double hostToNs(uint64_t t) { mach_timebase_info_data_t tb; mach_timebase_info(&tb); return double(t) * tb.numer / tb.denom; }

static AudioTimeStamp cur(World &w, OSStatus *rc = nullptr)
{
	AudioTimeStamp t;
	OSStatus r = w.dev()->getCurrentTime(&t);
	if (rc) *rc = r;
	return t;
}

static bool hasTime(World &w) { OSStatus rc; cur(w, &rc); return rc == 0; }

static void times()
{
	{	// nothing runs: no time
		World w;
		AudioTimeStamp t = {}, o;
		t.mSampleTime = 100; t.mFlags = kAudioTimeStampSampleTimeValid;
		OSStatus rc;
		cur(w, &rc);
		CHECK("not running: no current time", rc, kAudioHardwareNotRunningError);
		CHECK("not running: no translation", w.dev()->translateTime(&t, &o), kAudioHardwareNotRunningError);
		CHECK("not running: no start time", w.dev()->getNearestStartTime(&t, 0), kAudioHardwareNotRunningError);
		CHECK("not running: DeviceIsRunning 0", getU32(w.dev(), kAudioDevicePropertyDeviceIsRunning), 0);
	}
	{	// started, but the provider has published nothing: ticks are 0, and the time of frame 0 is not known
		World w;
		fake->autoPlay = false;
		Io io;
		const AudioDeviceIOProcID id = mk(w, io);
		w.dev()->start(id, nullptr, 0);
		CHECK("before the first device callback: the IOProc runs", waitFor([&] { return io.calls > 2; }), 1);
		CHECK("before the first device callback: DeviceIsRunning 1", getU32(w.dev(), kAudioDevicePropertyDeviceIsRunning), 1);
		OSStatus rc;
		cur(w, &rc);
		CHECK("before the first device callback: no current time", rc, kAudioHardwareNotRunningError);
		w.dev()->stop(id);
	}
	{	// playing on a device
		World w;
		w.dev()->setBufferSize(8 * 128);
		Io io;
		const AudioDeviceIOProcID id = mk(w, io);
		w.dev()->start(id, nullptr, 0);
		CHECK("playing: a time appears", waitFor([&] { return hasTime(w); }), 1);
		CHECK("playing: DeviceIsRunning 1", getU32(w.dev(), kAudioDevicePropertyDeviceIsRunning), 1);
		OSStatus rc;
		AudioTimeStamp a = cur(w, &rc), b = a;
		CHECK("playing: sample, host and rate scalar are valid", a.mFlags == (kAudioTimeStampSampleTimeValid | kAudioTimeStampHostTimeValid | kAudioTimeStampRateScalarValid) && a.mRateScalar == 1.0, 1);
		CHECK("playing: the host time is now", std::abs(hostToNs(mach_absolute_time()) - hostToNs(a.mHostTime)) < 100e6, 1);
		bool mono = true;
		for (int i = 0; i < 10; i++) { sleepMs(10); AudioTimeStamp n = cur(w); mono = mono && n.mSampleTime >= b.mSampleTime && n.mHostTime >= b.mHostTime; b = n; }
		CHECK("playing: time moves on and never goes back", mono && b.mSampleTime > a.mSampleTime, 1);
		const double frames = b.mSampleTime - a.mSampleTime, ns = hostToNs(b.mHostTime - a.mHostTime);
		CHECK("playing: the sample time runs about as fast as the host time (the fake's device is paced by sleeps)", frames > 0 && frames < 2 * ns * 48000 / 1e9 + 480, 1);
		AudioTimeStamp in = {}, out;
		in.mSampleTime = b.mSampleTime + 4800; in.mFlags = kAudioTimeStampSampleTimeValid;
		CHECK("translate: sample to host", w.dev()->translateTime(&in, &out), 0);
		CHECK("translate: 100 ms on is 100 ms later", std::abs(hostToNs(out.mHostTime) - hostToNs(b.mHostTime) - 100e6) < 5e6, 1);
		CHECK("translate: the sample stays", out.mSampleTime, in.mSampleTime);
		AudioTimeStamp back = {};
		back.mHostTime = out.mHostTime; back.mFlags = kAudioTimeStampHostTimeValid;
		AudioTimeStamp out2;
		CHECK("translate: host to sample", w.dev()->translateTime(&back, &out2), 0);
		CHECK("translate: and back is the same frame", std::abs(out2.mSampleTime - in.mSampleTime) <= 1, 1);
		AudioTimeStamp none = {};
		CHECK("translate: neither valid", w.dev()->translateTime(&none, &out), kAudioHardwareIllegalOperationError);
		{	// a guest's double that no integer can hold: an error, never a conversion (NaN, infinity, huge, and a host time so far ahead that its sample does not fit)
			const double bad[] = { NAN, INFINITY, -INFINITY, 1e30, -1e30, 9.5e18 };
			int rejected = 0, rejectedNearest = 0;
			for (double v : bad)
			{
				AudioTimeStamp x = {}, o2 = {};
				x.mSampleTime = v; x.mFlags = kAudioTimeStampSampleTimeValid;
				rejected += w.dev()->translateTime(&x, &o2) != 0;
				AudioTimeStamp y = x;
				rejectedNearest += w.dev()->getNearestStartTime(&y, 0) != 0;
			}
			CHECK("translate: NaN, infinity and huge sample times are errors", rejected, 6);
			CHECK("nearest: NaN, infinity and huge sample times are errors", rejectedNearest, 6);
			AudioTimeStamp h = {}, o3 = {};
			h.mHostTime = ~0ull; h.mFlags = kAudioTimeStampHostTimeValid;
			OSStatus hrc = w.dev()->translateTime(&h, &o3);
			CHECK("translate: a host time at the end of the range gives a sample time that fits, or an error", hrc != 0 || (o3.mSampleTime > -9e18 && o3.mSampleTime < 9e18), 1);
		}
		AudioTimeStamp q = {};
		q.mSampleTime = 1000; q.mFlags = kAudioTimeStampSampleTimeValid;
		AudioTimeStamp before = cur(w);
		CHECK("nearest: a block on", w.dev()->getNearestStartTime(&q, 0), 0);
		CHECK("nearest: a request in the past gives the next block from now, not the request", q.mSampleTime >= before.mSampleTime && q.mSampleTime < before.mSampleTime + 128 + 1500 && std::fmod(q.mSampleTime, 128) == 0, 1);
		AudioTimeStamp far = {};
		far.mSampleTime = before.mSampleTime + 10000; far.mFlags = kAudioTimeStampSampleTimeValid;
		CHECK("nearest: a request ahead is rounded up to a block", w.dev()->getNearestStartTime(&far, 0), 0);
		CHECK("nearest: ahead: the next block at or after it", far.mSampleTime >= before.mSampleTime + 10000 && far.mSampleTime < before.mSampleTime + 10000 + 128 && std::fmod(far.mSampleTime, 128) == 0, 1);
		CHECK("nearest: with a host time", q.mFlags & kAudioTimeStampHostTimeValid, kAudioTimeStampHostTimeValid);
		AudioTimeStamp edge = {};
		edge.mSampleTime = far.mSampleTime + 0; edge.mFlags = kAudioTimeStampSampleTimeValid;
		CHECK("nearest: a block boundary ahead stays", w.dev()->getNearestStartTime(&edge, 0) + (edge.mSampleTime != far.mSampleTime), 0);
		CHECK("nearest: an input start is refused", w.dev()->getNearestStartTime(&q, 1), kAudioHardwareUnsupportedOperationError);
		w.dev()->stop(id);
		cur(w, &rc);
		CHECK("stopped: no time", rc, kAudioHardwareNotRunningError);
	}
	{	// offscreen: the clock is virtual and only moves when the reader moves it
		World w;
		fake->mode = DH_MODE_OFFSCREEN;
		w.dev()->setBufferSize(8 * 128);
		Io io;
		const AudioDeviceIOProcID id = mk(w, io);
		w.dev()->start(id, nullptr, 0);
		CHECK("offscreen: a time at once", waitFor([&] { return hasTime(w); }), 1);
		AudioTimeStamp a = cur(w);
		CHECK("offscreen: frame 0 at virtual time 0", a.mSampleTime == 0 && a.mHostTime == 0, 1);
		sleepMs(60);
		AudioTimeStamp b = cur(w);
		CHECK("offscreen: real time passes, the time does not", b.mSampleTime == 0 && b.mHostTime == 0, 1);
		waitFor([&] { int c = io.calls; sleepMs(40); return c == io.calls; });
		fake->pull(2, 4800);
		CHECK("offscreen: a pull of 4800 frames moves it by 4800", waitFor([&] { return cur(w).mSampleTime == 4800; }), 1);
		sleepMs(30);
		AudioTimeStamp c = cur(w);
		CHECK("offscreen: the host time is 100 ms of virtual nanoseconds", c.mHostTime, 100000000);
		{	// and a guest's double that no integer can hold is refused here too
			const double bad[] = { NAN, INFINITY, -INFINITY, 1e30, -1e30, 9.5e18 };
			int rejected = 0;
			for (double v : bad) { AudioTimeStamp x = {}, o2 = {}; x.mSampleTime = v; x.mFlags = kAudioTimeStampSampleTimeValid; rejected += w.dev()->translateTime(&x, &o2) == kAudioHardwareIllegalOperationError; }
			CHECK("offscreen: NaN, infinity and huge sample times are refused", rejected, 6);
		}
		w.dev()->stop(id);
	}
	{	// two streams: the time is the oldest's, and does not jump when that one stops
		World w;
		w.dev()->setBufferSize(8 * 128);
		Io a, b;
		const AudioDeviceIOProcID ia = mk(w, a), ib = mk(w, b);
		w.dev()->start(ia, nullptr, 0);
		waitFor([&] { return hasTime(w); });
		sleepMs(300); // the channel of the second starts with frame 0 much later
		w.dev()->start(ib, nullptr, 0);
		waitFor([&] { return b.calls > 3; });
		sleepMs(50);
		const AudioTimeStamp before = cur(w);
		w.dev()->stop(ia);
		const AudioTimeStamp after = cur(w);
		CHECK("two streams: the time goes on when the older stops", after.mSampleTime >= before.mSampleTime && after.mSampleTime - before.mSampleTime < 48000 * 0.05, 1);
		CHECK("two streams: it is still the time since the first start", after.mSampleTime > 48000 * 0.15, 1);
		w.dev()->stop(ib);
	}
}

// The time stamps of the second stream are the device's time, also when the first stream's snapshot is late; and a reading that
// straddles a stop and a start does not fix the new line.
static void line()
{
	for (int late = 0; late < 2; late++)
	{
		World w;
		w.dev()->setBufferSize(8 * 128);
		Io a, b;
		const AudioDeviceIOProcID ia = mk(w, a), ib = mk(w, b);
		if (late) fake->clockDelayMs = 150; // the first clock call of the older stream takes 150 ms
		w.dev()->start(ia, nullptr, 0);
		if (late) { sleepMs(20); fake->clockDelayMs = 0; } else { waitFor([&] { return hasTime(w); }); sleepMs(300); }
		w.dev()->start(ib, nullptr, 0);
		waitFor([&] { return b.calls > 0 && hasTime(w); });
		sleepMs(20);
		// (late: the line of the first 150 ms is extrapolated from the start, and the clock puts the device's own zero some 40 ms later: 3000 frames)
		// the device's time now, taken back to the host time of the second stream's first call: that is what its inNow should have been
		AudioTimeStamp t = cur(w);
		double now = -1, want = -1;
		{ std::lock_guard<std::mutex> g(b.mu); if (!b.nowSample.empty()) { now = b.nowSample[0]; want = t.mSampleTime - hostToNs(t.mHostTime - b.nowHost[0]) * 48000 / 1e9; } }
		const char *n = late ? "two streams, the older one's clock is late: the second stream's inNow is on the device's line" : "two streams: the second stream's inNow is on the device's line";
		CHECK(n, now >= 0 && std::abs(now - want) < (late ? 3000 : 1000) && (late || now > 2000), 1);
		w.dev()->stop(ia); w.dev()->stop(ib);
	}
	{	// a reading that took long, across a stop and a start of the device
		World w;
		w.dev()->setBufferSize(8 * 128);
		Io a, b;
		const AudioDeviceIOProcID ia = mk(w, a), ib = mk(w, b);
		w.dev()->start(ia, nullptr, 0);
		waitFor([&] { return hasTime(w); });
		sleepMs(1000);
		const double before = cur(w).mSampleTime; // the line is far ahead (the fake runs slow: about 34000 after a second)
		DHGetHooks().timeGapMs = 150;
		OSStatus rc = 99;
		std::thread t([&] { AudioTimeStamp x; rc = w.dev()->getCurrentTime(&x); });
		sleepMs(30);
		DHGetHooks().timeGapMs = 0;
		w.dev()->stop(ia);
		w.dev()->start(ib, nullptr, 0);
		t.join();
		waitFor([&] { return b.calls > 3; });
		CHECK("a reading across a stop and a start is not kept", rc, kAudioHardwareNotRunningError);
		CHECK("the restarted device has its own time, not the old line", before > 48000 * 0.5 && cur(w).mSampleTime < before * 0.5, 1);
		w.dev()->stop(ib);
	}
}

// A provider whose snapshots jitter: what the backend answers never goes back, in the stamps and in getCurrentTime.
static void jitter()
{
	{
		World w;
		w.dev()->setBufferSize(8 * 128);
		fake->jitterTicks = 72000; // 3 ms on a 24 MHz clock: alternate snapshots say more than the last
		Io a;
		const AudioDeviceIOProcID ia = mk(w, a);
		w.dev()->start(ia, nullptr, 0);
		waitFor([&] { return hasTime(w); });
		int back = 0;
		double last = -1;
		for (int i = 0; i < 400; i++)
		{
			AudioTimeStamp t; w.dev()->getCurrentTime(&t);
			if (t.mSampleTime < last) back++;
			last = t.mSampleTime;
			sleepMs(1);
		}
		waitFor([&] { return a.calls > 150; });
		w.dev()->stop(ia);
		int sback = 0, hback = 0;
		{
			std::lock_guard<std::mutex> g(a.mu);
			for (size_t i = 1; i < a.nowSample.size(); i++) sback += a.nowSample[i] < a.nowSample[i - 1];
			for (size_t i = 1; i < a.outHost.size(); i++) hback += a.outHost[i] < a.outHost[i - 1];
		}
		CHECK("jittering snapshots: getCurrentTime never goes back", back, 0);
		CHECK("jittering snapshots: inNow never goes back", sback, 0);
		CHECK("jittering snapshots: the output host time never goes back", hback, 0);
	}
	{	// the older stream stops: the younger one is the device's clock, with its offset, and translating still lands on now
		World w;
		w.dev()->setBufferSize(8 * 128);
		Io a, b;
		const AudioDeviceIOProcID ia = mk(w, a), ib = mk(w, b);
		w.dev()->start(ia, nullptr, 0);
		waitFor([&] { return hasTime(w); });
		sleepMs(300);
		w.dev()->start(ib, nullptr, 0);
		waitFor([&] { return b.calls > 3; });
		w.dev()->stop(ia);
		sleepMs(30);
		AudioTimeStamp now = cur(w), in = {}, out = {}, in2 = {}, out2 = {};
		in.mSampleTime = now.mSampleTime; in.mFlags = kAudioTimeStampSampleTimeValid;
		CHECK("translate with an offset: sample to host", w.dev()->translateTime(&in, &out), 0);
		CHECK("translate with an offset: the sample of now is about the host time of now", std::abs(hostToNs(out.mHostTime) - hostToNs(now.mHostTime)) < 15e6, 1);
		in2.mHostTime = now.mHostTime; in2.mFlags = kAudioTimeStampHostTimeValid;
		CHECK("translate with an offset: host to sample", w.dev()->translateTime(&in2, &out2), 0);
		CHECK("translate with an offset: the host time of now is about the sample of now", std::abs(out2.mSampleTime - now.mSampleTime) < 48000 * 0.015, 1);
		w.dev()->stop(ib);
	}
}


// Two streams: the second one's inNow is within one period of the device's time line, at period 480 and at 4096 (pass 2, point 3).
static void skew(uint32_t period)
{
	World w;
	fake->period = period;
	w.dev()->setBufferSize(8 * 128);
	Io a, b;
	const AudioDeviceIOProcID ia = mk(w, a), ib = mk(w, b);
	w.dev()->start(ia, nullptr, 0);
	waitFor([&] { return hasTime(w); });
	sleepMs(300);
	std::atomic<double> worst{0};
	std::atomic<int> seen{0};
	b.onCall = [&](int call) {
		AudioTimeStamp t;
		if (call < 5 || w.dev()->getCurrentTime(&t) != 0) return;
		double inNow;
		{ std::lock_guard<std::mutex> g(b.mu); inNow = b.nowSample.back(); }
		const double d = std::abs(t.mSampleTime - inNow - hostToNs(t.mHostTime - b.nowHost.back()) * 48000 / 1e9);
		double w0 = worst; while (d > w0 && !worst.compare_exchange_weak(w0, d)) {}
		seen++;
	};
	w.dev()->start(ib, nullptr, 0);
	waitFor([&] { return seen >= 40; }, 20000);
	w.dev()->stop(ia); w.dev()->stop(ib);
	const std::string n = "two streams at period " + std::to_string(period) + ": ";
	CHECK(n + "enough calls were measured", seen >= 40, 1);
	CHECK(n + "the second stream's inNow is within one period of the device time", worst <= period + 128, 1); // one period, and a little for a loaded machine
}

// The older stream's clock is late by `ms`: the time of the device stands still for no longer than a moment once it is there, and the
// second stream's stamps never go back.
static void lateClock(int ms)
{
	World w;
	fake->period = 4096;
	w.dev()->setBufferSize(8 * 128);
	Io a, b;
	const AudioDeviceIOProcID ia = mk(w, a), ib = mk(w, b);
	fake->clockDelayMs = ms;
	w.dev()->start(ia, nullptr, 0);
	sleepMs(20);
	fake->clockDelayMs = 0;
	w.dev()->start(ib, nullptr, 0); // the device's first block is 85 ms away (period 4096): until then the second stream has only the line
	waitFor([&] { return hasTime(w); }, ms + 5000);
	double last = -1, still = 0; long stillMax = 0; int back = 0;
	auto lastMove = std::chrono::steady_clock::now();
	for (int i = 0; i < 300; i++)
	{
		AudioTimeStamp t;
		if (w.dev()->getCurrentTime(&t) == 0)
		{
			if (t.mSampleTime < last) back++;
			if (t.mSampleTime > last) lastMove = std::chrono::steady_clock::now();
			stillMax = std::max(stillMax, long(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - lastMove).count()));
			last = t.mSampleTime;
		}
		sleepMs(4);
		beat();
	}
	(void)still;
	int sback = 0; double stuckMax = 0;
	{
		std::lock_guard<std::mutex> g(b.mu);
		uint64_t lastMoved = b.nowHost.empty() ? 0 : b.nowHost[0];
		for (size_t i = 1; i < b.nowSample.size(); i++)
		{
			sback += b.nowSample[i] < b.nowSample[i - 1];
			if (b.nowSample[i] > b.nowSample[i - 1]) lastMoved = b.nowHost[i];
			stuckMax = std::max(stuckMax, hostToNs(b.nowHost[i] - lastMoved) / 1e6); // ms without progress
		}
	}
	w.dev()->stop(ia); w.dev()->stop(ib);
	const std::string n = "the older clock is " + std::to_string(ms) + " ms late: ";
	CHECK(n + "the device time never goes back", back, 0);
	CHECK(n + "it stands still for no longer than 40 ms", stillMax <= 40, 1);
	CHECK(n + "the second stream's inNow never goes back", sback, 0);
	CHECK(n + "the second stream's inNow moves on meanwhile (no 60 ms without progress)", stuckMax < 60, 1); // the clock of a late first stream puts the device's zero some 40 ms after the line that was extrapolated from the start: a short hold, then it goes on
}


// After a gap of the device (its frames stop, its ticks go on) a stream that starts soon after is on the time of the OLDER stream, not on the line
// that still walks towards it at a tenth of the time (M1 of the review of part A: 265 ms apart for as long as the older one played).
static double distanceAB(Io &a, Io &b)
{
	std::lock_guard<std::mutex> g1(a.mu), g2(b.mu);
	if (a.nowSample.empty() || b.nowSample.empty()) return 1e9;
	return std::abs(b.nowSample.back() - (a.nowSample.back() + hostToNs(1) * (double(b.nowHost.back()) - double(a.nowHost.back())) * 48000 / 1e9));
}

static void afterGap(int gapMs)
{
	World w;
	DHGetTuning().stallMs = 5000; // a gap is not a stall: the stream stays
	Io a, b;
	const AudioDeviceIOProcID ia = mk(w, a), ib = mk(w, b);
	w.dev()->start(ia, nullptr, 0);
	waitFor([&] { return hasTime(w); }, 3000);
	sleepMs(300);
	fake->gap = true; sleepMs(gapMs); fake->gap = false;
	sleepMs(60);
	w.dev()->start(ib, nullptr, 0);
	sleepMs(gapMs + 700); // the older stream holds its time for the length of the gap (it follows its own clock), then both agree
	const double d = distanceAB(a, b);
	w.dev()->stop(ia); w.dev()->stop(ib);
	CHECK("after a gap of " + std::to_string(gapMs) + " ms a later stream is on the time of the older one (within 3 ms)", d < 144, 1);
}

// Stamps that lie ahead of now (a real provider names the time the block WILL play): the time starts below 0, never goes back, and the nearest
// start time right after the first clock is the first period (it failed while the time was below 0).
static void ahead()
{
	World w;
	fake->aheadUs = 30000;
	Io a;
	const AudioDeviceIOProcID ia = mk(w, a);
	w.dev()->start(ia, nullptr, 0);
	waitFor([&] { return hasTime(w); }, 3000);
	AudioTimeStamp now = cur(w), io = {};
	io.mHostTime = now.mHostTime; io.mFlags = kAudioTimeStampHostTimeValid;
	const OSStatus rc = w.dev()->getNearestStartTime(&io, 0);
	double last = -1e18; int back = 0;
	for (int i = 0; i < 100; i++) { OSStatus r; AudioTimeStamp t = cur(w, &r); if (r == 0) { back += t.mSampleTime < last; last = t.mSampleTime; } sleepMs(3); }
	w.dev()->stop(ia);
	CHECK("stamps 30 ms ahead: the nearest start time is there right after the first clock", rc, 0);
	CHECK("stamps 30 ms ahead: the time never goes back", back, 0);
}

// The three properties that no order test shows (review of part A, section 3).
static void lineProps()
{
	{	// offscreen: the time is held by the helper when the stream that was read further stops (the older clock of the rest says less)
		World w;
		fake->mode = DH_MODE_OFFSCREEN;
		w.dev()->setBufferSize(8 * 128);
		Io a, b;
		const AudioDeviceIOProcID ia = mk(w, a), ib = mk(w, b);
		w.dev()->start(ia, nullptr, 0);
		waitFor([&] { return hasTime(w); });
		w.dev()->start(ib, nullptr, 0);
		waitFor([&] { return b.calls > 2; });
		waitFor([&] { int c = a.calls; sleepMs(40); return c == a.calls; });
		fake->pull(2, 9600);
		waitFor([&] { return cur(w).mSampleTime == 9600; });
		w.dev()->stop(ia);
		OSStatus rc; AudioTimeStamp t = cur(w, &rc);
		CHECK("offscreen: the time does not go back when the stream that was read further stops", rc == 0 && t.mSampleTime >= 9600, 1);
		w.dev()->stop(ib);
	}
	{	// a clock that jitters by 5 ms: the line follows it by a tenth, never by a jump (against the host time the call returns)
		World w;
		w.dev()->setBufferSize(8 * 128);
		mach_timebase_info_data_t tb; mach_timebase_info(&tb);
		fake->jitterTicks = 5000000ull * tb.denom / tb.numer;
		Io a;
		const AudioDeviceIOProcID ia = mk(w, a);
		w.dev()->start(ia, nullptr, 0);
		waitFor([&] { return hasTime(w); });
		sleepMs(50);
		double worst = 0; AudioTimeStamp p = cur(w);
		for (int i = 0; i < 800; i++)
		{
			std::this_thread::sleep_for(std::chrono::microseconds(700));
			AudioTimeStamp t = cur(w);
			const double dh = hostToNs(t.mHostTime) - hostToNs(p.mHostTime), ds = t.mSampleTime - p.mSampleTime;
			if (dh > 0) worst = std::max(worst, ds - 1.1 * dh * 48000 / 1e9);
			p = t;
		}
		w.dev()->stop(ia);
		CHECK("a clock that jitters by 5 ms: the line never moves faster than 1.1 of the host time", worst < 3, 1);
	}
	{	// change of track with the clock of the new stream held: the line goes on at the nominal rate (it does not stand)
		World w;
		w.dev()->setBufferSize(8 * 128);
		Io a, b;
		const AudioDeviceIOProcID ia = mk(w, a), ib = mk(w, b);
		w.dev()->start(ia, nullptr, 0);
		waitFor([&] { return hasTime(w); });
		sleepMs(100);
		fake->clockDelayOnly = 3; fake->clockDelayMs = 1500;
		w.dev()->start(ib, nullptr, 0);
		sleepMs(60);
		w.dev()->stop(ia);
		AudioTimeStamp t0 = cur(w);
		sleepMs(300);
		AudioTimeStamp t1 = cur(w);
		const double rate = (t1.mSampleTime - t0.mSampleTime) / (hostToNs(t1.mHostTime - t0.mHostTime) * 48000 / 1e9);
		fake->clockDelayMs = 0;
		w.dev()->stop(ib);
		CHECK("change of track, the new clock held: the time goes on at the host's rate", rate > 0.9 && rate < 1.1, 1);
	}
}

// What a call of `io` finds: the device's time now, taken back to the host time of the call, minus the call's inNow.
struct Err
{
	std::atomic<double> worst{0}, last{0};
	std::atomic<int> seen{0};
	void attach(World &w, Io &io, int from, std::function<void(int)> first = nullptr)
	{
		io.onCall = [this, &w, &io, from, first](int call) {
			if (call == 1 && first) first(call);
			AudioTimeStamp t;
			if (call < from || w.dev()->getCurrentTime(&t) != 0) return;
			double inNow; uint64_t h;
			{ std::lock_guard<std::mutex> g(io.mu); inNow = io.nowSample.back(); h = io.nowHost.back(); }
			const double d = std::abs(t.mSampleTime - inNow - hostToNs(t.mHostTime - h) * 48000 / 1e9);
			last = d;
			double w0 = worst; while (d > w0 && !worst.compare_exchange_weak(w0, d)) {}
			seen++;
		};
	}
};

// The rules of the line, in the orders that matter. One period is 480 frames here; the slack is for a loaded machine.
static void rules()
{
	{	// change of track: A plays a while, B starts, A stops before B has its first clock (held 120 ms)
		World w;
		w.dev()->setBufferSize(8 * 128);
		Io a, b; Err eb;
		const AudioDeviceIOProcID ia = mk(w, a), ib = mk(w, b);
		w.dev()->start(ia, nullptr, 0);
		waitFor([&] { return hasTime(w); });
		sleepMs(1500); // the line is far from 0
		fake->clockDelayMs = 120;
		eb.attach(w, b, 1);
		w.dev()->start(ib, nullptr, 0);
		sleepMs(20);
		fake->clockDelayMs = 0;
		w.dev()->stop(ia);
		waitFor([&] { return eb.seen >= 60; }, 20000);
		const double t1 = cur(w).mSampleTime;
		sleepMs(300);
		const double moved = cur(w).mSampleTime - t1;
		w.dev()->stop(ib);
		CHECK("change of track: B's inNow is on the line (within a period)", eb.seen >= 60 && eb.worst <= 480 + 256, 1);
		CHECK("change of track: the line is not 0 and runs at the nominal rate after A's stop", t1 > 48000 * 0.8 && moved > 0.85 * 0.3 * 48000, 1);
	}
	{	// A's first call takes 900 ms: B, started at 300 ms, gets its clock first; later A's clock comes
		World w;
		w.dev()->setBufferSize(8 * 128);
		Io a, b; Err ea, eb;
		const AudioDeviceIOProcID ia = mk(w, a), ib = mk(w, b);
		ea.attach(w, a, 5, [](int) { sleepMs(900); });
		eb.attach(w, b, 5);
		w.dev()->start(ia, nullptr, 0);
		sleepMs(300);
		w.dev()->start(ib, nullptr, 0);
		waitFor([&] { return ea.seen >= 60 && eb.seen >= 60; }, 30000);
		sleepMs(500);
		CHECK("A's first call is 900 ms: A is within a period of the line", ea.seen >= 60 && ea.worst <= 480 + 256, 1);
		CHECK("A's first call is 900 ms: B is within a period of the line", eb.seen >= 60 && eb.worst <= 480 + 256, 1);
		CHECK("A's first call is 900 ms: and still, after 500 ms more (B does not stay off the line)", ea.last <= 480 + 256 && eb.last <= 480 + 256, 1);
		w.dev()->stop(ia); w.dev()->stop(ib);
	}
	{	// A stops while B runs (B started later): B does not move on the line
		World w;
		w.dev()->setBufferSize(8 * 128);
		Io a, b; Err eb;
		const AudioDeviceIOProcID ia = mk(w, a), ib = mk(w, b);
		w.dev()->start(ia, nullptr, 0);
		waitFor([&] { return hasTime(w); });
		eb.attach(w, b, 5);
		w.dev()->start(ib, nullptr, 0);
		waitFor([&] { return eb.seen >= 30; }, 20000);
		const double before = cur(w).mSampleTime;
		w.dev()->stop(ia);
		eb.worst = 0; eb.seen = 0;
		waitFor([&] { return eb.seen >= 60; }, 20000);
		const double after = cur(w).mSampleTime;
		w.dev()->stop(ib);
		CHECK("A stops: B stays within a period of the line", eb.worst <= 480 + 256, 1);
		CHECK("A stops: the time does not go back", after > before, 1);
	}
}

void timesSection() { times(); line(); jitter(); skew(480); skew(4096); lateClock(100); lateClock(500); lateClock(2000); rules(); afterGap(300); afterGap(900); ahead(); lineProps(); }
