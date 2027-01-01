// SPDX-License-Identifier: GPL-3.0-only
#include "dhb_test.h"
#include <string.h>
#include <unistd.h>
#include <thread>
#include <chrono>

Fake *fake;
std::atomic<long> beats{0};
std::mutex lastMu;
std::string lastName;
int failed, ran;

static int32_t fConnect(uint32_t *c, uint32_t *m) { return fake->connect(c, m); }
static int32_t fOpen(uint32_t c, dh_audio_desc *d, uint32_t *ch) { return fake->open(c, d, ch); }
static int32_t fWrite(uint32_t c, uint32_t ch, const void *b, uint32_t n, uint32_t t, uint32_t *w) { return fake->write(c, ch, b, n, t, w); }
static int32_t fClock(uint32_t c, uint32_t ch, dh_audio_clock_t *o) { return fake->clock(c, ch, o); }
static int32_t fClose(uint32_t c, uint32_t ch) { return fake->close(c, ch); }
static int32_t fGetDevice(uint32_t c, DHApiDeviceInfo *o) { return fake->getDevice(c, o); }
// Two providers: one with the call dh_audio_get_device, and one without it (the backend then opens and closes a channel to ask).
const DHApi &DHGetApi()
{
	static const DHApi without = { fConnect, fOpen, fWrite, fClock, fClose, nullptr }, with = { fConnect, fOpen, fWrite, fClock, fClose, fGetDevice };
	return fake && fake->haveGetDevice ? with : without;
}

static void sleepMs(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

void link()
{
	{	// a provider that is there: one connect, one open and close at the first question, none at the next
		World w;
		CHECK("nothing asked at creation", fake->connects + fake->opens, 0);
		DHHandle h;
		CHECK("ready", w.ensure(&h), kDHReady);
		CHECK("one connect", fake->connects, 1);
		CHECK("one probe open", fake->opens, 1);
		CHECK("and its close", fake->closes, 1);
		CHECK("rate of the provider", h.fmt.rate, 48000);
		CHECK("period of the provider", h.fmt.period, 480);
		CHECK("latency of the provider", h.fmt.latencyFrames, 960);
		CHECK("not offscreen", h.offscreen, 0);
		CHECK("ready again", w.ensure(), kDHReady);
		CHECK("still one open", fake->opens, 1);
		CHECK("still one connect", fake->connects, 1);
	}
	{	// an offscreen provider is known as such
		World w;
		fake->mode = DH_MODE_OFFSCREEN;
		DHHandle h;
		w.ensure(&h);
		CHECK("offscreen", h.offscreen, 1);
	}
	{	// no provider yet: asked again only after the retry time, found when it comes
		World w;
		fake->connectRc = DH_E_PROVIDER;
		CHECK("no provider: none", w.ensure(), kDHNone);
		CHECK("no provider: none again", w.ensure(), kDHNone);
		CHECK("asked once, not for every question", fake->connects, 1);
		fake->connectRc = DH_OK;
		sleepMs(100);
		CHECK("after the retry time the device is there", w.ensure(), kDHReady);
	}
	{	// the first open fails because the Mac has no output: none, later yes
		World w;
		fake->script(fake->openScript, DH_E_PROVIDER);
		CHECK("open fails with DH_E_PROVIDER: none", w.ensure(), kDHNone);
		sleepMs(100);
		CHECK("and then it works", w.ensure(), kDHReady);
		CHECK("the connection was made once", fake->connects, 1);
	}
	{	// the provider is gone: final, never asked again
		World w;
		fake->connectRc = DH_E_PROVIDER_GONE;
		CHECK("gone", w.ensure(), kDHGone);
		fake->connectRc = DH_OK;
		sleepMs(100);
		CHECK("gone: still gone after the retry time", w.ensure(), kDHGone);
		CHECK("gone: not asked again", fake->connects, 1);
	}
	{	// an open right after a close can be DH_E_LIMIT: tried again for a short time
		World w;
		for (int i = 0; i < 5; i++) fake->script(fake->openScript, DH_E_LIMIT);
		CHECK("LIMIT then ok", w.ensure(), kDHReady);
		CHECK("five refused, one taken", fake->opens, 6);
	}
	{	// the provider's words are input
		World w;
		fake->rate = 0;
		CHECK("rate 0: none", w.ensure(), kDHNone);
		CHECK("rate 0: the probe channel was closed", fake->closes, 1);
	}
	{
		World w;
		fake->rate = 1000000;
		CHECK("rate 1e6: none", w.ensure(), kDHNone);
	}
	{	// the format of the device changes after a start
		World w;
		DHHandle h;
		w.ensure(&h);
		fake->rate = 44100;
		DHStale();
		DHHandle h2;
		w.ensure(&h2);
		CHECK("a new format is asked for, and kept", h2.fmt.rate, 44100);
		CHECK("a new rate is a new generation", h2.fmt.generation != h.fmt.generation, 1);
	}
	{	// no device any more: the next question asks after the retry time, and the first to say so is told
		World w;
		w.ensure();
		CHECK("dead: the first is told", DHMarkDead(), 1);
		CHECK("dead: the second is not", DHMarkDead(), 0);
		CHECK("dead: none", w.ensure(), kDHNone);
		sleepMs(100);
		CHECK("dead: alive again after the retry time", w.ensure(), kDHReady);
	}
}

void props()
{
	{	// a device that is there: what it answers
		World w;
		CHECK("Devices: the output", getSize(w.sys(), kAudioHardwarePropertyDevices), sizeof(AudioObjectID));
		CHECK("default output", getU32(w.sys(), kAudioHardwarePropertyDefaultOutputDevice), kDHOutputObject);
		CHECK("default system output", getU32(w.sys(), kAudioHardwarePropertyDefaultSystemOutputDevice), kDHOutputObject);
		CHECK("default input: none", getU32(w.sys(), kAudioHardwarePropertyDefaultInputDevice), 0);
		Float64 r = 0; UInt32 sz = sizeof(r);
		getProp(w.dev(), kAudioDevicePropertyNominalSampleRate, &r, &sz);
		CHECK("nominal rate of the provider", r, 48000);
		CHECK("latency in frames", getU32(w.dev(), kAudioDevicePropertyLatency), 20000u * 48000 / 1000000);
		CHECK("one stream on the output scope", getSize(w.dev(), kAudioDevicePropertyStreams, kAudioObjectPropertyScopeOutput), sizeof(AudioStreamID));
		CHECK("none on the input scope", getSize(w.dev(), kAudioDevicePropertyStreams, kAudioObjectPropertyScopeInput), 0);
		AudioBufferList l[2]; UInt32 ls = sizeof(l);
		CHECK("stream configuration", getProp(w.dev(), kAudioDevicePropertyStreamConfiguration, l, &ls, kAudioObjectPropertyScopeOutput), 0);
		CHECK("one buffer of two channels", l[0].mNumberBuffers == 1 && l[0].mBuffers[0].mNumberChannels == 2, 1);
		CHECK("alive", getU32(w.dev(), kAudioDevicePropertyDeviceIsAlive), 1);
		CHECK("the stream object is the backend's", DHIsStreamObject(kDHStreamObjectBase | kDHOutputObject), 1);
		CHECK("another object is not", DHIsStreamObject(kDHOutputObject), 0);
		CHECK("one probe for all of it", fake->opens, 1);
	}
	{	// no provider: empty, and what the device says about it
		World w;
		fake->connectRc = DH_E_PROVIDER;
		CHECK("no device: Devices empty", getSize(w.sys(), kAudioHardwarePropertyDevices), 0);
		CHECK("no device: default output 0", getU32(w.sys(), kAudioHardwarePropertyDefaultOutputDevice), 0);
		CHECK("no device: alive 0", getU32(w.dev(), kAudioDevicePropertyDeviceIsAlive), 0);
		UInt32 size = 4, v = 0;
		CHECK("no device: a property is a bad object", getProp(w.dev(), kAudioDevicePropertyLatency, &v, &size), kAudioHardwareBadObjectError);
		fake->connectRc = DH_OK;
		sleepMs(100);
		CHECK("later the device is in the list", getSize(w.sys(), kAudioHardwarePropertyDevices), sizeof(AudioObjectID));
	}
	{	// buffer size and format
		World w;
		getSize(w.sys(), kAudioHardwarePropertyDevices);
		CHECK("buffer size 0", w.dev()->setBufferSize(0), paramErr);
		CHECK("not whole frames", w.dev()->setBufferSize(8 * 200 + 1), paramErr);
		CHECK("127 frames", w.dev()->setBufferSize(8 * 127), paramErr);
		CHECK("2049 frames", w.dev()->setBufferSize(8 * 2049), paramErr);
		CHECK("128 frames", w.dev()->setBufferSize(8 * 128), 0);
		CHECK("2048 frames", w.dev()->setBufferSize(8 * 2048), 0);
		AudioObjectPropertyAddress fa = { kAudioDevicePropertyStreamFormat, kAudioObjectPropertyScopeGlobal, 0 };
		AudioStreamBasicDescription f = w.dev()->asbd();
		CHECK("the format is float32 at the provider's rate", f.mSampleRate == 48000 && f.mBitsPerChannel == 32 && (f.mFormatFlags & kAudioFormatFlagIsFloat), 1);
		AudioStreamBasicDescription g = f; g.mSampleRate = 44100;
		CHECK("a foreign rate is refused", w.dev()->setPropertyData(&fa, 0, nullptr, sizeof(g), &g), kAudioDeviceUnsupportedFormatError);
		g = f; g.mChannelsPerFrame = 3;
		CHECK("three channels refused", w.dev()->setPropertyData(&fa, 0, nullptr, sizeof(g), &g), kAudioDeviceUnsupportedFormatError);
		g = f; g.mFormatFlags = kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked; g.mBitsPerChannel = 16;
		CHECK("integer refused", w.dev()->setPropertyData(&fa, 0, nullptr, sizeof(g), &g), kAudioDeviceUnsupportedFormatError);
		g = f; g.mChannelsPerFrame = 1;
		CHECK("mono accepted", w.dev()->setPropertyData(&fa, 0, nullptr, sizeof(g), &g), 0);
		AudioObjectPropertyAddress ra = { kAudioDevicePropertyNominalSampleRate, kAudioObjectPropertyScopeGlobal, 0 };
		Float64 rate = 44100;
		CHECK("another nominal rate refused", w.dev()->setPropertyData(&ra, 0, nullptr, sizeof(rate), &rate), kAudioHardwareUnsupportedOperationError);
		rate = 48000;
		CHECK("the same nominal rate accepted", w.dev()->setPropertyData(&ra, 0, nullptr, sizeof(rate), &rate), 0);
	}
}

// A hang is a failure that names the last check that passed: no lock of the backend may be held across what a client can call.
static void watchdog()
{
	long last = -1; int still = 0;
	for (;;)
	{
		std::this_thread::sleep_for(std::chrono::milliseconds(500));
		const long b = beats;
		if (b != last) { last = b; still = 0; continue; }
		if (++still < 60) continue;
		std::lock_guard<std::mutex> g(lastMu);
		printf("FAIL hang: no progress for 30 s after '%s'\n", lastName.c_str());
		fflush(stdout);
		_exit(3);
	}
}

int main(int argc, char **argv)
{
	setvbuf(stdout, nullptr, _IOLBF, 0); // a crash must not eat the lines before it
	std::thread(watchdog).detach();
	const char *only = argc > 1 ? argv[1] : "";
	auto on = [&](const char *n) { return !*only || !strcmp(only, n); };
	if (on("link")) link();
	if (on("props")) props();
	if (on("streams")) streams();
	if (on("deaths")) deaths();
	if (on("races")) races();
	if (on("times")) timesSection();
	if (on("life")) life();
	if (on("devices")) devices();
	printf("%d checks, %d failed\n", ran, failed);
	return failed ? 1 : 0;
}
