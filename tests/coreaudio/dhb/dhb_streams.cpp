// SPDX-License-Identifier: GPL-3.0-only
// Streams: what the IOProc sees, what reaches the provider, and how a stream ends.
#include "dhb_io.h"
#include <algorithm>
#include <mach/mach_time.h>

static AudioDeviceIOProcID mk(World &w, Io &io)
{
	AudioDeviceIOProcID id = nullptr;
	w.dev()->createIOProcID(Io::proc, &io, &id);
	return id;
}

static uint32_t liveNow()
{
	std::lock_guard<std::mutex> g(fake->mu);
	uint32_t n = 0;
	for (auto &c : fake->ch) n += c.second.open;
	return n;
}

// The ramp the IOProc wrote must be in the ring as it was, whatever the writes did: frame k carries k, in both channels.
static bool rampOk(uint32_t ch, int calls, uint32_t block, const char **why)
{
	std::lock_guard<std::mutex> g(fake->mu);
	const auto &d = fake->ch[ch].data;
	const size_t n = d.size() / 2;
	*why = "";
	if (d.size() % 2) { *why = "odd"; return false; }
	if (n > size_t(calls) * block || n + block < size_t(calls) * block) { *why = "count"; return false; }
	for (size_t i = 0; i < n; i++)
		if (d[2 * i] != float(i) || d[2 * i + 1] != float(i)) { *why = "value"; return false; }
	return true;
}

static void play(const char *name, bool partialOk)
{
	World w;
	fake->record = true; fake->partialOk = partialOk;
	DHGetTuning().writeTimeoutUs = 2000; // the ring is full most of the time: writes time out after taking some frames
	w.dev()->setBufferSize(8 * 128);
	Io io;
	const AudioDeviceIOProcID id = mk(w, io);
	const uint64_t t0 = mach_absolute_time();
	CHECK(std::string(name) + ": start", w.dev()->start(id, nullptr, 0), 0);
	CHECK(std::string(name) + ": the IOProc runs", waitFor([&] { return io.calls >= 40; }), 1);
	CHECK(std::string(name) + ": running", w.dev()->running(), 1);
	CHECK(std::string(name) + ": start twice", w.dev()->start(id, nullptr, 0), paramErr);
	CHECK(std::string(name) + ": stop", w.dev()->stop(id), 0);
	CHECK(std::string(name) + ": not running", w.dev()->running(), 0);
	CHECK(std::string(name) + ": channel closed", liveNow(), 0);
	CHECK(std::string(name) + ": stop again", w.dev()->stop(id), kAudioHardwareNotRunningError);
	const char *why;
	CHECK(std::string(name) + ": every frame in order, none twice or lost", rampOk(2, io.calls, 128, &why), 1);
	CHECK(std::string(name) + ": timeouts happened", fake->writes > io.calls, 1);
	mach_timebase_info_data_t tb; mach_timebase_info(&tb);
	const uint64_t tol = 200ull * 1000000 * tb.denom / tb.numer;
	bool mono = true, step = true;
	for (size_t i = 1; i < io.outHost.size(); i++)
	{
		mono = mono && io.outHost[i] >= io.outHost[i - 1] && io.nowHost[i] >= io.nowHost[i - 1] && io.nowSample[i] >= io.nowSample[i - 1];
		step = step && io.outSample[i] >= io.outSample[i - 1] + 128;
	}
	CHECK(std::string(name) + ": first block is sample 0", io.outSample[0], 0);
	CHECK(std::string(name) + ": the clock is not started: stamps are near now", io.outHost[0] >= t0 && io.outHost[0] <= t0 + tol, 1);
	CHECK(std::string(name) + ": host times never go back", mono, 1);
	CHECK(std::string(name) + ": each block is at least one block on", step, 1);
}

// Offscreen: the clock is virtual, so the numbers are exact.
static void offscreen()
{
	World w;
	fake->mode = DH_MODE_OFFSCREEN; fake->record = true;
	w.dev()->setBufferSize(8 * 128);
	Io io;
	const AudioDeviceIOProcID id = mk(w, io);
	CHECK("offscreen: start", w.dev()->start(id, nullptr, 0), 0);
	// ring: max(2 * 128, 2 * 480 + 128) = 1088 -> 2048 frames = 16 blocks, and one block rendered and waiting to be written
	auto settled = [&] { int c = io.calls; std::this_thread::sleep_for(std::chrono::milliseconds(60)); return c == io.calls; };
	CHECK("offscreen: fills the ring and waits", waitFor(settled), 1);
	CHECK("offscreen: 16 blocks fit, one waits", io.calls, 17);
	bool exact = true;
	for (int k = 0; k < io.calls; k++) exact = exact && io.outSample[k] == 128.0 * k;
	CHECK("offscreen: block k is sample 128 k", exact, 1);
	fake->pull(2, 128);
	CHECK("offscreen: one block taken, one more called", waitFor([&] { return io.calls == 18; }), 1);
	CHECK("offscreen: no silence, so the next sample is on", io.outSample[17], 128.0 * 17);
	CHECK("offscreen: virtual host times are those of the frames", io.outHost[17] >= io.outHost[16], 1);
	waitFor(settled);
	const int before = io.calls;
	const uint32_t taken = fake->pull(2, 5000);
	CHECK("offscreen: the ring is emptied by the pull", taken > 0 && taken < 5000, 1);
	CHECK("offscreen: the writer goes on", waitFor([&] { return io.calls > before + 1; }), 1);
	CHECK("offscreen: after silence the sample time jumps by block + silence", io.outSample[before] - io.outSample[before - 1], 128 + (5000 - taken));
	CHECK("offscreen: stop", w.dev()->stop(id), 0);
	CHECK("offscreen: a stalled ring is no end of the stream", liveNow(), 0);
}

static void ringSizes()
{
	const uint32_t blocks[] = { 128, 512, 2048 }, periods[] = { 480, 512, 4096 };
	for (uint32_t b : blocks)
		for (uint32_t p : periods)
		{
			World w;
			fake->period = p;
			w.dev()->setBufferSize(8 * b);
			Io io;
			const AudioDeviceIOProcID id = mk(w, io);
			char name[64]; snprintf(name, sizeof name, "ring for block %u, period %u", b, p);
			uint32_t need = std::max(2 * b, 2 * p + b), ring = 256;
			while (ring < need) ring <<= 1;
			CHECK(std::string(name) + ": start", w.dev()->start(id, nullptr, 0), 0);
			CHECK(std::string(name) + ": granted", fake->ch[2].ring, ring);
			w.dev()->stop(id);
		}
	{	// the period of this open is bigger than that of the probe: open again with a bigger ring
		World w;
		w.dev()->setBufferSize(8 * 128);
		Io io;
		const AudioDeviceIOProcID id = mk(w, io);
		DHHandle h;
		w.ensure(&h);
		fake->period = 4096;
		CHECK("new period: start", w.dev()->start(id, nullptr, 0), 0);
		CHECK("new period: opened twice", fake->opens, 3);
		CHECK("new period: one channel is live", liveNow(), 1);
		CHECK("new period: its ring fits", fake->ch[3].ring, 16384);
		w.dev()->stop(id);
	}
	{	// the second open throws after the first channel was closed, and that number is another stream's by then: the start fails and closes nothing of the other's
		World w;
		w.dev()->setBufferSize(8 * 128);
		Io io;
		const AudioDeviceIOProcID id = mk(w, io);
		w.ensure();
		fake->period = 4096;
		fake->throwAtOpen = 3; fake->reuseOnThrow = true;
		CHECK("a throw at the second open: the start fails, no exception reaches the caller", w.dev()->start(id, nullptr, 0), kAudioHardwareUnspecifiedError);
		std::lock_guard<std::mutex> g(fake->mu);
		CHECK("a throw at the second open: the first channel was closed once", fake->closedN[2], 1);
		CHECK("a throw at the second open: the stream that has the number now is still open", fake->ch[2].open, 1);
	}
	{	// the same for the rate change: the asking again after the close throws
		World w;
		Io io;
		const AudioDeviceIOProcID id = mk(w, io);
		w.ensure();
		fake->rate = 44100; fake->throwAtOpen = 3; fake->reuseOnThrow = true;
		CHECK("a throw after a rate change: the start fails, no exception reaches the caller", w.dev()->start(id, nullptr, 0), kAudioHardwareUnspecifiedError);
		std::lock_guard<std::mutex> g(fake->mu);
		CHECK("a throw after a rate change: the first channel was closed once", fake->closedN[2], 1);
		CHECK("a throw after a rate change: the stream that has the number now is still open", fake->ch[2].open, 1);
	}
	{	// and the device changed its rate between those two opens: the start fails, and both channels are closed
		World w;
		w.dev()->setBufferSize(8 * 128);
		Io io;
		const AudioDeviceIOProcID id = mk(w, io);
		w.ensure();
		fake->period = 4096;
		fake->rateScript = { 48000, 44100 };
		CHECK("new period and a new rate at the second open: the start fails", w.dev()->start(id, nullptr, 0), kAudioDeviceUnsupportedFormatError);
		CHECK("new period and a new rate at the second open: opened twice", fake->opens, 3);
		CHECK("new period and a new rate at the second open: nothing is live", liveNow() + w.dev()->running(), 0);
	}
}

static void rateChange()
{
	World w;
	Listener l; l.listen(w.dev(), kAudioDevicePropertyNominalSampleRate); l.listen(w.dev(), kAudioDevicePropertyStreamFormat);
	Io io;
	const AudioDeviceIOProcID id = mk(w, io);
	w.ensure();
	fake->rate = 44100; // another default device since the probe
	CHECK("rate change: this start fails", w.dev()->start(id, nullptr, 0), kAudioDeviceUnsupportedFormatError);
	CHECK("rate change: nothing runs", w.dev()->running() + liveNow(), 0);
	CHECK("rate change: the rate is told", waitFor([&] { return l.rate == 1 && l.format == 1; }), 1);
	CHECK("rate change: the device has the new rate", w.dev()->asbd().mSampleRate, 44100);
	CHECK("rate change: the next start works", w.dev()->start(id, nullptr, 0), 0);
	CHECK("rate change: and plays", waitFor([&] { return io.calls > 2; }), 1);
	w.dev()->stop(id);
	{	// a rate that is not one: the channel of that open is closed again
		World w2;
		Io io2;
		const AudioDeviceIOProcID id2 = mk(w2, io2);
		w2.ensure();
		fake->rate = 1000000;
		CHECK("rate 1e6 at start: fails", w2.dev()->start(id2, nullptr, 0), kAudioHardwareBadDeviceError);
		CHECK("rate 1e6 at start: its channel is closed", liveNow(), 0);
	}
	{	// the provider changes the rate of a running channel: that stream ends
		World w3;
		Listener l3; l3.listen(w3.dev(), kAudioDevicePropertyIOStoppedAbnormally); l3.listen(w3.dev(), kAudioDevicePropertyNominalSampleRate);
		Io io3;
		const AudioDeviceIOProcID id3 = mk(w3, io3);
		w3.dev()->start(id3, nullptr, 0);
		waitFor([&] { return io3.calls > 2; });
		{ std::lock_guard<std::mutex> g(fake->mu); fake->ch[2].rate = 44100; fake->rate = 44100; }
		CHECK("rate of a running channel changes: it ends", waitFor([&] { return l3.stopped == 1 && !w3.dev()->running(); }), 1);
		CHECK("rate of a running channel changes: the new rate is told at once, with no query", waitFor([&] { return l3.rate == 1; }), 1);
		CHECK("rate of a running channel changes: the device has it", w3.dev()->asbd().mSampleRate, 44100);
		w3.dev()->stop(id3);
	}
}

static void errors()
{
	{	// an open that fails: a status, nothing running, nothing open
		const int32_t codes[] = { DH_E_INVAL, DH_E_HANDLE, DH_E_VERSION, DH_E_TOO_BIG, DH_E_TIMEOUT, DH_E_DISCONNECTED, DH_E_FAULT, DH_E_PROVIDER, DH_E_UNSUPPORTED, DH_E_PROVIDER_GONE };
		for (int32_t rc : codes)
		{
			World w;
			Io io;
			const AudioDeviceIOProcID id = mk(w, io);
			w.ensure();
			fake->script(fake->openScript, rc);
			char name[64]; snprintf(name, sizeof name, "open fails with %d", rc);
			CHECK(std::string(name) + ": start fails", w.dev()->start(id, nullptr, 0) != 0, 1);
			CHECK(std::string(name) + ": nothing runs or stays open", w.dev()->running() + liveNow() + io.calls, 0);
			CHECK(std::string(name) + ": stop says so", w.dev()->stop(id), kAudioHardwareNotRunningError);
		}
		World w;
		Io io;
		const AudioDeviceIOProcID id = mk(w, io);
		w.ensure();
		DHGetTuning().limitRetryMs = 30;
		for (int i = 0; i < 500; i++) fake->script(fake->openScript, DH_E_LIMIT);
		CHECK("open stays LIMIT: start fails", w.dev()->start(id, nullptr, 0), kAudioHardwareNotRunningError);
		CHECK("a start with no such ID", w.dev()->start(reinterpret_cast<AudioDeviceIOProcID>(99), nullptr, 0), paramErr);
	}
	{	// a call that fails while playing: the stream ends, the client is told once, the channel is closed
		struct Case { const char *name; bool onWrite; int32_t rc; bool ends; };
		const Case cases[] = {
			{ "write INVAL", true, DH_E_INVAL, true }, { "write FAULT", true, DH_E_FAULT, true }, { "write TOO_BIG", true, DH_E_TOO_BIG, true },
			{ "write LIMIT", true, DH_E_LIMIT, true }, { "write VERSION", true, DH_E_VERSION, true }, { "write PROVIDER", true, DH_E_PROVIDER, true },
			{ "write UNSUPPORTED", true, DH_E_UNSUPPORTED, true }, { "write HANDLE", true, DH_E_HANDLE, true },
			{ "write DISCONNECTED", true, DH_E_DISCONNECTED, true }, { "write TIMEOUT", true, DH_E_TIMEOUT, false },
			{ "write reports more than it was given", true, 0, true },
			{ "clock INVAL", false, DH_E_INVAL, true }, { "clock HANDLE", false, DH_E_HANDLE, true }, { "clock DISCONNECTED", false, DH_E_DISCONNECTED, true },
			{ "clock PROVIDER", false, DH_E_PROVIDER, true },
		};
		for (const Case &c : cases)
		{
			World w;
			Listener l; l.listen(w.dev(), kAudioDevicePropertyIOStoppedAbnormally);
			Io io;
			const AudioDeviceIOProcID id = mk(w, io);
			CHECK(std::string(c.name) + ": start", w.dev()->start(id, nullptr, 0), 0);
			waitFor([&] { return io.calls >= 3; });
			if (c.onWrite && !c.rc) fake->overCount = true; else fake->script(c.onWrite ? fake->writeScript : fake->clockScript, c.rc);
			if (c.ends)
			{
				CHECK(std::string(c.name) + ": the client is told", waitFor([&] { return l.stopped == 1; }), 1);
				CHECK(std::string(c.name) + ": not running", waitFor([&] { return !w.dev()->running(); }), 1);
				CHECK(std::string(c.name) + ": channel closed", waitFor([&] { return liveNow() == 0; }), 1);
				CHECK(std::string(c.name) + ": stop says so", w.dev()->stop(id), kAudioHardwareNotRunningError);
			}
			else
			{
				const int n = io.calls;
				CHECK(std::string(c.name) + ": plays on", waitFor([&] { return io.calls > n + 3; }), 1);
				CHECK(std::string(c.name) + ": nobody is told", l.stopped, 0);
				w.dev()->stop(id);
			}
			DHDrain();
		}
	}
}

void streams()
{
	play("play", false);
	play("play, partial writes answer ok", true);
	offscreen();
	ringSizes();
	rateChange();
	errors();
}
