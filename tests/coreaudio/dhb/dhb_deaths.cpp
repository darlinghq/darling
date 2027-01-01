// SPDX-License-Identifier: GPL-3.0-only
// Streams that end, the provider that goes away, and the device's liveness.
#include "dhb_io.h"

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

static void goneAndCut()
{
	{	// the provider dies while two streams play: both end, everybody is told once, and it is final
		World w;
		Listener d, s; d.listen(w.dev(), kAudioDevicePropertyIOStoppedAbnormally); d.listen(w.dev(), kAudioDevicePropertyDeviceIsAlive);
		s.listen(w.sys(), kAudioHardwarePropertyDevices); s.listen(w.sys(), kAudioHardwarePropertyDefaultOutputDevice);
		Io a, b;
		const AudioDeviceIOProcID ia = mk(w, a), ib = mk(w, b);
		w.dev()->start(ia, nullptr, 0); w.dev()->start(ib, nullptr, 0);
		waitFor([&] { return a.calls > 2 && b.calls > 2; });
		fake->goneNow();
		CHECK("gone: both streams ended", waitFor([&] { return d.stopped == 2 && !w.dev()->running(); }), 1);
		CHECK("gone: the device is told it is dead, once", waitFor([&] { return d.alive == 1; }), 1);
		CHECK("gone: the list of devices changed", waitFor([&] { return s.devices == 1 && s.defOut == 1; }), 1);
		CHECK("gone: no device", w.ensure(), kDHGone);
		CHECK("gone: both channels closed", liveNow(), 0);
		CHECK("gone: it is not alive", getU32(w.dev(), kAudioDevicePropertyDeviceIsAlive), 0);
		CHECK("gone: start fails", w.dev()->start(ia, nullptr, 0), kAudioHardwareBadDeviceError);
		DHDrain();
		CHECK("gone: nobody is told twice", d.alive + s.devices, 2);
	}
	{	// the provider cut one channel, and the device is still there: that stream ends, a new start works
		World w;
		Listener d; d.listen(w.dev(), kAudioDevicePropertyIOStoppedAbnormally); d.listen(w.dev(), kAudioDevicePropertyDeviceIsAlive);
		Io a;
		const AudioDeviceIOProcID ia = mk(w, a);
		w.dev()->start(ia, nullptr, 0);
		waitFor([&] { return a.calls > 2; });
		fake->cut(2);
		CHECK("cut: the stream ends", waitFor([&] { return d.stopped == 1 && !w.dev()->running(); }), 1);
		DHDrain();
		CHECK("cut: the device is alive", d.alive, 0);
		CHECK("cut: start again", w.dev()->start(ia, nullptr, 0), 0);
		const int n = a.calls;
		CHECK("cut: plays again", waitFor([&] { return a.calls > n + 2; }), 1);
		w.dev()->stop(ia);
	}
	{	// the provider cut a channel and has no device any more: the device is dead, and comes back later
		World w;
		Listener d; d.listen(w.dev(), kAudioDevicePropertyDeviceIsAlive);
		Io a;
		const AudioDeviceIOProcID ia = mk(w, a);
		w.dev()->start(ia, nullptr, 0);
		waitFor([&] { return a.calls > 2; });
		fake->script(fake->openScript, DH_E_PROVIDER);
		fake->cut(2);
		CHECK("cut and no device: told", waitFor([&] { return d.alive == 1; }), 1);
		CHECK("cut and no device: none", w.ensure(), kDHNone);
		sleepMs(100);
		CHECK("cut and no device: back after the retry time", w.ensure(), kDHReady);
	}
	{	// too many channels says nothing about the device
		World w;
		DHGetTuning().limitRetryMs = 30;
		Listener d; d.listen(w.dev(), kAudioDevicePropertyDeviceIsAlive); d.listen(w.dev(), kAudioDevicePropertyIOStoppedAbnormally);
		Io a;
		const AudioDeviceIOProcID ia = mk(w, a);
		w.dev()->start(ia, nullptr, 0);
		waitFor([&] { return a.calls > 2; });
		for (int i = 0; i < 1000; i++) fake->script(fake->openScript, DH_E_LIMIT);
		fake->cut(2);
		CHECK("cut and LIMIT: the stream ends", waitFor([&] { return d.stopped == 1; }), 1);
		DHDrain();
		CHECK("cut and LIMIT: the device is not dead", d.alive, 0);
	}
}

static void stalls()
{
	{	// a device that takes nothing after the first frames: the stream ends after stallMs
		World w;
		DHGetTuning().stallMs = 150;
		fake->autoPlay = false; // the ring takes what fits and then nothing
		Listener d; d.listen(w.dev(), kAudioDevicePropertyIOStoppedAbnormally);
		Io a;
		const AudioDeviceIOProcID ia = mk(w, a);
		w.dev()->start(ia, nullptr, 0);
		CHECK("stall: the stream ends", waitFor([&] { return d.stopped == 1 && !w.dev()->running(); }), 1);
	}
	{	// a device that never took a frame is still starting (a Bluetooth output): no end
		World w;
		DHGetTuning().stallMs = 100;
		fake->starve = true; // every write times out with nothing taken
		Listener d; d.listen(w.dev(), kAudioDevicePropertyIOStoppedAbnormally);
		Io a;
		const AudioDeviceIOProcID ia = mk(w, a);
		w.dev()->start(ia, nullptr, 0);
		sleepMs(500);
		CHECK("slow start: still running after five stall times", w.dev()->running() && d.stopped == 0, 1);
		w.dev()->stop(ia);
	}
	{	// offscreen nothing plays until a test reads: never a stall
		World w;
		DHGetTuning().stallMs = 100;
		fake->mode = DH_MODE_OFFSCREEN;
		Listener d; d.listen(w.dev(), kAudioDevicePropertyIOStoppedAbnormally);
		Io a;
		const AudioDeviceIOProcID ia = mk(w, a);
		w.dev()->start(ia, nullptr, 0);
		sleepMs(500);
		CHECK("offscreen: no stall", w.dev()->running() && d.stopped == 0, 1);
		w.dev()->stop(ia);
	}
}

void deaths()
{
	goneAndCut();
	stalls();
}
