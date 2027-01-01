// SPDX-License-Identifier: GPL-3.0-only
// dh_audio_devinfo: the provider's cache of the default output device (its id, rate, period, latency, presence), for dh_audio_get_device. The first fill asks
// CoreAudio (up to 150 ms) and runs on the audio start queue, never on the control queue; after that CoreAudio property listeners, run on a queue of their own,
// only mark the cache stale and refill it. generation goes up once per real change (another device id, rate, period, latency or presence), not once per
// notification. The listeners are added BEFORE the probe, and the probe is repeated when a listener fired while it ran, so no change falls between them.
// Nothing here opens or starts a device.
#include "dh_audio_devinfo.h"
#include "dh_audio_engine_int.h"
#include <CoreAudio/CoreAudio.h>
#include <dispatch/dispatch.h>
#include <pthread.h>
#include <stdatomic.h>

static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
static dh_devinfo cur;            // flags 0 and generation 0 until the first fill
static uint32_t cur_id;           // the default device the values belong to
static int valid, listening;
static AudioObjectID watched;     // the device whose rate and buffer size we listen to (on lq only)
static dispatch_queue_t lq;
static atomic_uint fired;         // counts listener calls

int dh_devinfo_get(dh_devinfo *out)
{
	pthread_mutex_lock(&mu); int v = valid; if (v) *out = cur; pthread_mutex_unlock(&mu);
	return v;
}

void dh_devinfo_set(uint32_t id, uint32_t flags, uint32_t rate, uint32_t period, uint32_t latency) // the result of a probe, or a test's stand-in for a listener call
{
	pthread_mutex_lock(&mu);
	if (!valid || cur_id != id || cur.flags != flags || cur.rate_hz != rate || cur.period_frames != period || cur.latency_frames != latency) {
		cur_id = id; cur.flags = flags; cur.rate_hz = rate; cur.period_frames = period; cur.latency_frames = latency; cur.generation++;
	}
	valid = 1;
	pthread_mutex_unlock(&mu);
}

static uint32_t default_id(void)
{
	AudioObjectPropertyAddress def = { kAudioHardwarePropertyDefaultOutputDevice, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain };
	AudioObjectID id = 0; UInt32 sz = sizeof id;
	return AudioObjectGetPropertyData(kAudioObjectSystemObject, &def, 0, NULL, &sz, &id) == noErr ? id : 0;
}

static void watch(void);
static void probe_now(void)
{
	for (int i = 0; i < 4; i++) { // again if a listener fired meanwhile (the values may be from before the change)
		unsigned f0 = atomic_load(&fired); uint32_t id = default_id(), rate = 0, period = 0, latency = 0;
		if (id && !dh_aeng_dev_probe(&rate, &period, &latency)) dh_devinfo_set(id, DH_AUDIO_DEVICE_PRESENT, rate, period, latency);
		else dh_devinfo_set(0, 0, 0, 0, 0);
		if (atomic_load(&fired) == f0) break;
	}
}
static void refill(void *ctx) { (void)ctx; watch(); probe_now(); } // on lq: the listeners first, then the probe
static OSStatus listener(AudioObjectID o, UInt32 n, const AudioObjectPropertyAddress *a, void *ctx) { (void)o; (void)n; (void)a; (void)ctx; atomic_fetch_add(&fired, 1); dispatch_async_f(lq, NULL, refill); return noErr; }

// On lq: listen to the device that is the default now (and stop listening to the one that was).
static void watch(void)
{
	AudioObjectID id = default_id();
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
		dispatch_sync_f(lq, NULL, refill); // the listeners exist before the first probe
	}
}

// Test only, and in the SHIPPED provider: the suite runs the shipped dh-provider, so the function is in the product build and is held back at run time only (hook 3 of DHA_DEVICE refuses
// it unless the provider is a --test provider and the connection a DH_TEST one; a guest of a real provider gets DH_E_INVAL). It changes the buffer size of the process's own setting of the default device.
// Hook 3 of DHA_DEVICE (a --test provider, a DH_TEST connection): set the buffer size of the default output device in THIS process (the setting is the process's
// own, other programs keep theirs), so that the device listener has to fire. 0, or -1 if there is no device or CoreAudio refuses.
int dh_devinfo_test_buffer(uint32_t frames)
{
	AudioObjectID id = default_id(); AudioObjectPropertyAddress p = { kAudioDevicePropertyBufferFrameSize, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain };
	UInt32 v = frames;
	return id && frames && AudioObjectSetPropertyData(id, &p, 0, NULL, sizeof v, &v) == noErr ? 0 : -1;
}
