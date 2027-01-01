// SPDX-License-Identifier: GPL-3.0-only
// dh_audio_devinfo: the provider's cache of the default output device (rate, period, latency, presence), for dh_audio_get_device. The first fill asks CoreAudio
// (up to 150 ms) and runs on the audio start queue, never on the control queue; after that CoreAudio property listeners, run on a queue of their own, only
// mark the cache stale and refill it. generation goes up once per real change of the values, not once per notification. Nothing here opens or starts a device.
#include "dh_audio_devinfo.h"
#include "dh_audio_engine_int.h"
#include <CoreAudio/CoreAudio.h>
#include <dispatch/dispatch.h>
#include <pthread.h>

static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
static dh_devinfo cur;            // flags 0 and generation 0 until the first fill
static int valid, listening;
static AudioObjectID watched;     // the device whose rate and buffer size we listen to
static dispatch_queue_t lq;

int dh_devinfo_get(dh_devinfo *out)
{
	pthread_mutex_lock(&mu); int v = valid; if (v) *out = cur; pthread_mutex_unlock(&mu);
	return v;
}

void dh_devinfo_set(uint32_t flags, uint32_t rate, uint32_t period, uint32_t latency) // the result of a probe, or a test's stand-in for a listener call
{
	pthread_mutex_lock(&mu);
	if (!valid || cur.flags != flags || cur.rate_hz != rate || cur.period_frames != period || cur.latency_frames != latency) {
		cur.flags = flags; cur.rate_hz = rate; cur.period_frames = period; cur.latency_frames = latency; cur.generation++;
	}
	valid = 1;
	pthread_mutex_unlock(&mu);
}

static void probe_now(void)
{
	uint32_t rate = 0, period = 0, latency = 0;
	if (dh_aeng_dev_probe(&rate, &period, &latency)) dh_devinfo_set(0, 0, 0, 0);
	else dh_devinfo_set(DH_AUDIO_DEVICE_PRESENT, rate, period, latency);
}

static void watch(void);
static void refill(void *ctx) { (void)ctx; probe_now(); watch(); } // on lq
static OSStatus listener(AudioObjectID o, UInt32 n, const AudioObjectPropertyAddress *a, void *ctx) { (void)o; (void)n; (void)a; (void)ctx; dispatch_async_f(lq, NULL, refill); return noErr; }

// On lq (or the first fill): listen to the device that is the default now, and to the default itself.
static void watch(void)
{
	AudioObjectPropertyAddress def = { kAudioHardwarePropertyDefaultOutputDevice, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain };
	AudioObjectID id = 0; UInt32 sz = sizeof id;
	if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &def, 0, NULL, &sz, &id) != noErr) id = 0;
	if (id == watched) return;
	AudioObjectPropertyAddress p[2] = { { kAudioDevicePropertyNominalSampleRate, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain },
	                                    { kAudioDevicePropertyBufferFrameSize, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain } };
	for (int i = 0; i < 2; i++) {
		if (watched) AudioObjectRemovePropertyListener(watched, &p[i], listener, NULL);
		if (id) AudioObjectAddPropertyListener(id, &p[i], listener, NULL);
	}
	watched = id;
}

void dh_devinfo_fill(void) // start queue: the first question
{
	static dispatch_once_t once;
	dispatch_once(&once, ^{ lq = dispatch_queue_create("dh.audio.devinfo", DISPATCH_QUEUE_SERIAL); });
	pthread_mutex_lock(&mu); int l = listening; listening = 1; pthread_mutex_unlock(&mu);
	if (!l) {
		AudioObjectPropertyAddress def = { kAudioHardwarePropertyDefaultOutputDevice, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain };
		AudioObjectAddPropertyListener(kAudioObjectSystemObject, &def, listener, NULL);
		dispatch_sync_f(lq, NULL, refill); // the listeners exist before the first answer, so no change is missed between them
	}
}
