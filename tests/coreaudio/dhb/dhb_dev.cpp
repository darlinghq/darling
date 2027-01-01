// SPDX-License-Identifier: GPL-3.0-only
// The device as the provider describes it: a rate that changed while the device was gone, the latency after a rate change, a device that is
// not there, the cheap question dh_audio_get_device, and property reads against a rate that changes.
#include "dhb_io.h"

static AudioDeviceIOProcID mk(World &w, Io &io)
{
	AudioDeviceIOProcID id = nullptr;
	w.dev()->createIOProcID(Io::proc, &io, &id);
	return id;
}

// The device goes away and comes back at another rate. Whoever learns of it first (a property read, or a start) announces the rate and then
// the return, before anything is done with the new rate.
static void returnAtNewRate(bool viaStart)
{
	World w;
	Listener d, s;
	d.listen(w.dev(), kAudioDevicePropertyDeviceIsAlive); d.listen(w.dev(), kAudioDevicePropertyNominalSampleRate); d.listen(w.dev(), kAudioDevicePropertyStreamFormat);
	s.listen(w.sys(), kAudioHardwarePropertyDevices);
	Io a;
	const AudioDeviceIOProcID ia = mk(w, a);
	w.dev()->start(ia, nullptr, 0);
	waitFor([&] { return a.calls > 2; });
	fake->script(fake->openScript, DH_E_PROVIDER);
	fake->cut(2);
	waitFor([&] { return d.alive == 1 && s.devices == 1; });
	DHDrain();
	fake->rate = 44100;
	sleepMs(100); // past the retry time
	std::atomic<int> rateAtCall{-1}, aliveAtCall{-1};
	a.onCall = [&](int) { if (rateAtCall < 0) { rateAtCall = d.rate.load(); aliveAtCall = d.alive.load(); } };
	a.calls = 0;
	const std::string how = viaStart ? "start after a return at another rate: " : "property read after a return at another rate: ";
	if (viaStart)
	{
		CHECK(how + "the start works", w.dev()->start(ia, nullptr, 0), 0);
		CHECK(how + "the rate was announced before the start returned", d.rate, 1);
		CHECK(how + "the return was announced before the start returned", d.alive, 2);
		waitFor([&] { return a.calls > 1; });
		CHECK(how + "both were announced before the first IOProc call", rateAtCall == 1 && aliveAtCall == 2, 1);
		w.dev()->stop(ia);
	}
	else
	{
		CHECK(how + "the device is alive", getU32(w.dev(), kAudioDevicePropertyDeviceIsAlive), 1);
		CHECK(how + "the rate was announced by then", d.rate, 1);
		CHECK(how + "the return was announced by then", d.alive, 2);
	}
	CHECK(how + "the rate comes before the return", d.at(kAudioDevicePropertyNominalSampleRate) >= 0 && d.at(kAudioDevicePropertyNominalSampleRate) < d.at(kAudioDevicePropertyDeviceIsAlive, 1), 1);
	CHECK(how + "the list of devices was announced", s.devices, 2);
	CHECK(how + "the object has the new rate", w.dev()->asbd().mSampleRate, 44100);
	if (!viaStart)
	{
		CHECK(how + "a start plays at the new rate", w.dev()->start(ia, nullptr, 0), 0);
		w.dev()->stop(ia);
	}
}

// The device changes its rate between the probe and a start: that start fails, and the latency that is then reported is the device's.
static void latencyAfterRateChange()
{
	World w;
	Io a;
	const AudioDeviceIOProcID ia = mk(w, a);
	Listener d; d.listen(w.dev(), kAudioDevicePropertyNominalSampleRate);
	w.ensure();
	CHECK("latency before: the device's", getU32(w.dev(), kAudioDevicePropertyLatency), 960);
	fake->rate = 44100;
	CHECK("rate change: this start fails", w.dev()->start(ia, nullptr, 0), kAudioDeviceUnsupportedFormatError);
	CHECK("rate change: the rate was announced", d.rate, 1);
	CHECK("rate change: the latency is the device's at the new rate, without the target", getU32(w.dev(), kAudioDevicePropertyLatency), 882);
	CHECK("rate change: the next start plays", w.dev()->start(ia, nullptr, 0), 0);
	waitFor([&] { return a.calls > 2; });
	CHECK("latency while playing: still the device's", getU32(w.dev(), kAudioDevicePropertyLatency), 882);
	w.dev()->stop(ia);
}

static void absentDevice()
{
	World w;
	fake->connectRc = DH_E_PROVIDER_GONE;
	AudioObjectPropertyAddress lat = { kAudioDevicePropertyLatency, kAudioObjectPropertyScopeGlobal, 0 }, alive = { kAudioDevicePropertyDeviceIsAlive, kAudioObjectPropertyScopeGlobal, 0 };
	CHECK("no device: no latency property", w.dev()->hasProperty(&lat), 0);
	CHECK("no device: the alive property is there", w.dev()->hasProperty(&alive), 1);
	World v;
	CHECK("a device: the latency property is there", v.dev()->hasProperty(&lat), 1);
}

// The same questions with a provider that has dh_audio_get_device: no channel is opened to ask.
static void getDevice()
{
	World w;
	fake->haveGetDevice = true;
	DHHandle h;
	CHECK("get_device: ready", w.ensure(&h), kDHReady);
	CHECK("get_device: asked once, no channel opened", fake->getDevices * 10 + fake->opens, 10);
	CHECK("get_device: rate, period, latency", h.fmt.rate == 48000 && h.fmt.period == 480 && h.fmt.latencyFrames == 960, 1);
	const uint32_t gen = h.fmt.generation;
	CHECK("get_device: the generation is the provider's", gen, fake->deviceGen);
	Io a;
	const AudioDeviceIOProcID ia = mk(w, a);
	CHECK("get_device: a start plays", w.dev()->start(ia, nullptr, 0), 0);
	waitFor([&] { return a.calls > 2; });
	w.dev()->stop(ia);
	fake->noDevice = true; fake->deviceGen = gen + 1;
	DHStale();
	CHECK("get_device: no device (DH_OK, flags 0) is no device", w.ensure(), kDHNone);
	fake->noDevice = false;
	sleepMs(100);
	DHHandle h2;
	CHECK("get_device: the device is back", w.ensure(&h2), kDHReady);
	CHECK("get_device: with a new generation", h2.fmt.generation, gen + 1);
}

// Property reads on another thread while the rate changes and streams start: the rate and the buffer size are read under the same lock.
// The rate changed and the device is gone when the start asks again: the loss is announced like any other, and so is the return.
static void lostAfterRateChange()
{
	World w;
	fake->haveGetDevice = true;
	Listener d;
	d.listen(w.dev(), kAudioDevicePropertyDeviceIsAlive);
	Io a;
	const AudioDeviceIOProcID ia = mk(w, a);
	w.ensure();
	fake->rate = 44100;     // the open of the start shows it
	fake->noDevice = true; fake->deviceGen++; // and the question after it finds no device
	CHECK("lost in the question after a rate change: the start fails", w.dev()->start(ia, nullptr, 0) != 0, 1);
	DHDrain();
	CHECK("lost in the question after a rate change: the device is not alive", getU32(w.dev(), kAudioDevicePropertyDeviceIsAlive), 0);
	CHECK("lost in the question after a rate change: the loss was announced, once", d.alive.load(), 1);
	fake->noDevice = false; fake->deviceGen++;
	sleepMs(100);
	CHECK("lost in the question after a rate change: the device is back", getU32(w.dev(), kAudioDevicePropertyDeviceIsAlive), 1);
	CHECK("lost in the question after a rate change: the return was announced", d.alive.load(), 2);
	w.dev()->destroyIOProcID(ia);
}

// A device that was never there is not lost: its first appearance is no return.
static void neverThere()
{
	World w;
	Listener d;
	d.listen(w.dev(), kAudioDevicePropertyDeviceIsAlive);
	fake->haveGetDevice = true;
	fake->noDevice = true;
	CHECK("never there: not alive", getU32(w.dev(), kAudioDevicePropertyDeviceIsAlive), 0);
	fake->noDevice = false;
	sleepMs(100);
	CHECK("never there: alive when it comes", getU32(w.dev(), kAudioDevicePropertyDeviceIsAlive), 1);
	CHECK("never there: nothing was announced", d.alive.load(), 0);
}

static void readsAgainstRate()
{
	World w;
	w.ensure();
	std::atomic<bool> quit{false};
	std::atomic<long> reads{0};
	std::thread r([&] {
		while (!quit)
		{
			getU32(w.dev(), kAudioDevicePropertyBufferFrameSize); getU32(w.dev(), kAudioDevicePropertyLatency);
			AudioStreamBasicDescription f; UInt32 sz = sizeof(f); getProp(w.dev(), kAudioDevicePropertyStreamFormat, &f, &sz);
			Float64 rate; sz = sizeof(rate); getProp(w.dev(), kAudioDevicePropertyNominalSampleRate, &rate, &sz);
			w.dev()->validateFormat(&f);
			reads++;
		}
	});
	Io a;
	const AudioDeviceIOProcID ia = mk(w, a);
	for (int i = 0; i < 40; i++)
	{
		fake->rate = i % 2 ? 48000 : 44100;
		DHStale();
		w.dev()->refreshFormat();
		w.dev()->setBufferSize(8 * (128 + 64 * (i % 4)));
		if (w.dev()->start(ia, nullptr, 0) == 0) { sleepMs(2); w.dev()->stop(ia); }
		beat();
	}
	quit = true; r.join();
	CHECK("property reads against changes of the rate: the reader ran", reads > 10, 1);
	w.dev()->destroyIOProcID(ia);
}

// setBufferSize reads the format under its lock: while a new rate is being written (the lock is held for 150 ms), it waits. (The reads in
// setPropertyData and StreamConfiguration come after a call that takes the lock, so timing cannot show them; only ThreadSanitizer can.)
static void lockedReads()
{
	World w;
	w.ensure();
	using Clock = std::chrono::steady_clock;
	auto took = [&](const std::function<void()> &f) {
		fake->rate = fake->rate == 48000 ? 44100 : 48000;
		DHStale();
		DHGetHooks().fmtGapMs = 150;
		std::thread t([&] { w.dev()->refreshFormat(); });
		sleepMs(40); // the writer holds the lock now
		const auto t0 = Clock::now();
		f();
		const long ms = long(std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - t0).count());
		t.join();
		DHGetHooks().fmtGapMs = 0;
		return ms;
	};
	CHECK("setBufferSize reads the format under the lock", took([&] { w.dev()->setBufferSize(8 * 256); }) >= 60, 1);
}

void devices()
{
	lockedReads();
	returnAtNewRate(false);
	returnAtNewRate(true);
	latencyAfterRateChange();
	absentDevice();
	getDevice();
	lostAfterRateChange();
	neverThere();
	readsAgainstRate();
}
