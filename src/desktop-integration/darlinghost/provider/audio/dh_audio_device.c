// SPDX-License-Identifier: GPL-3.0-only
// dh_audio_device: the CoreAudio sink, C only. The render callback is real-time: it calls dh_aeng_run and nothing else that waits,
// allocates, logs or sends a message (dh_aeng_run ends in semaphore_signal, which is a trap that does none of that).
// The default output unit plays 2 channels of float at the device's nominal rate, which we read and never set; it follows a change of
// the default device and converts our rate to the new one. We change no device property and no volume.
#include "dh_audio_engine_int.h"
#include <AudioToolbox/AudioToolbox.h>
#include <CoreAudio/CoreAudio.h>
#include <mach/mach_time.h>
#include <stdlib.h>
#include <string.h>

enum { OUT_CHANNELS = 2 };
typedef struct { AudioComponentInstance au; int initialized, started; uint64_t next; } dev;

static int get(AudioObjectID o, AudioObjectPropertySelector sel, AudioObjectPropertyScope scope, void *p, UInt32 n) {
	AudioObjectPropertyAddress a = { sel, scope, kAudioObjectPropertyElementMain };
	UInt32 sz = n;
	return AudioObjectGetPropertyData(o, &a, 0, NULL, &sz, p) == noErr && sz == n;
}

static int default_device(AudioDeviceID *id) {
	AudioObjectPropertyAddress a = { kAudioHardwarePropertyDefaultOutputDevice, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain };
	UInt32 sz;
	*id = kAudioObjectUnknown;
	if (!get(kAudioObjectSystemObject, kAudioHardwarePropertyDefaultOutputDevice, kAudioObjectPropertyScopeGlobal, id, sizeof *id) || *id == kAudioObjectUnknown) return 0;
	a.mSelector = kAudioDevicePropertyStreams; a.mScope = kAudioObjectPropertyScopeOutput;
	return AudioObjectGetPropertyDataSize(*id, &a, 0, NULL, &sz) == noErr && sz >= sizeof(AudioStreamID);
}

int dh_aeng_have_device(void) { AudioDeviceID id; return default_device(&id); }

int32_t dh_aeng_dev_probe(uint32_t *rate, uint32_t *period, uint32_t *latency) {
	AudioDeviceID id;
	Float64 hz = 0;
	UInt32 buf = 0, lat = 0, safety = 0, slat = 0;
	AudioStreamID st[8];
	AudioObjectPropertyAddress a = { kAudioDevicePropertyStreams, kAudioObjectPropertyScopeOutput, kAudioObjectPropertyElementMain };
	UInt32 sz = sizeof st;
	if (!default_device(&id)) return DH_E_PROVIDER;
	if (!get(id, kAudioDevicePropertyNominalSampleRate, kAudioObjectPropertyScopeGlobal, &hz, sizeof hz) ||
	    !get(id, kAudioDevicePropertyBufferFrameSize, kAudioObjectPropertyScopeGlobal, &buf, sizeof buf) ||
	    !get(id, kAudioDevicePropertyLatency, kAudioObjectPropertyScopeOutput, &lat, sizeof lat))
		return DH_E_PROVIDER;
	get(id, kAudioDevicePropertySafetyOffset, kAudioObjectPropertyScopeOutput, &safety, sizeof safety); // absent on some devices: 0
	if (AudioObjectGetPropertyData(id, &a, 0, NULL, &sz, st) == noErr && sz >= sizeof st[0]) get(st[0], kAudioStreamPropertyLatency, kAudioObjectPropertyScopeGlobal, &slat, sizeof slat);
	if (!(hz >= 8000.0 && hz <= 384000.0) || !buf) return DH_E_PROVIDER;
	*rate = (uint32_t)hz; *period = buf; *latency = lat + safety + slat + buf;
	return DH_OK;
}

static OSStatus render(void *ref, AudioUnitRenderActionFlags *flags, const AudioTimeStamp *ts, UInt32 bus, UInt32 frames, AudioBufferList *io) {
	dh_aeng *e = ref;
	dev *d = e->dev;
	AudioBuffer *b = &io->mBuffers[0];
	uint64_t ticks = ts->mFlags & kAudioTimeStampHostTimeValid ? ts->mHostTime : mach_absolute_time();
	uint64_t fr = ts->mFlags & kAudioTimeStampSampleTimeValid && ts->mSampleTime >= 0 ? (uint64_t)ts->mSampleTime : d->next;
	(void)bus;
	if (io->mNumberBuffers != 1 || b->mNumberChannels != OUT_CHANNELS || !b->mData || b->mDataByteSize / (OUT_CHANNELS * sizeof(float)) < frames) {
		for (UInt32 i = 0; i < io->mNumberBuffers; i++) memset(io->mBuffers[i].mData, 0, io->mBuffers[i].mDataByteSize);
		*flags |= kAudioUnitRenderAction_OutputIsSilence;
		return noErr;
	}
	d->next = fr + frames;
	dh_aeng_run(e, b->mData, frames, OUT_CHANNELS, ticks, fr);
	if (e->flags & DH_AENG_MUTE) { memset(b->mData, 0, (size_t)frames * OUT_CHANNELS * sizeof(float)); *flags |= kAudioUnitRenderAction_OutputIsSilence; }
	return noErr;
}

void dh_aeng_dev_stop(dh_aeng *e) {
	dev *d = e->dev;
	if (!d) return;
	if (d->started) AudioOutputUnitStop(d->au); // returns when no callback is running, and none starts again
	if (d->initialized) AudioUnitUninitialize(d->au);
	if (d->au) AudioComponentInstanceDispose(d->au);
	free(d);
	e->dev = NULL;
}

int32_t dh_aeng_dev_open(dh_aeng *e) {
	AudioComponentDescription cd = { kAudioUnitType_Output, kAudioUnitSubType_DefaultOutput, kAudioUnitManufacturer_Apple, 0, 0 };
	AudioStreamBasicDescription f = { (Float64)e->rate, kAudioFormatLinearPCM, kAudioFormatFlagsNativeFloatPacked, OUT_CHANNELS * 4, 1, OUT_CHANNELS * 4, OUT_CHANNELS, 32, 0 };
	AURenderCallbackStruct cb = { render, e };
	AudioComponent c = AudioComponentFindNext(NULL, &cd);
	dev *d = calloc(1, sizeof *d);
	if (!d) return DH_E_LIMIT;
	e->dev = d;
	if (!c || AudioComponentInstanceNew(c, &d->au) != noErr) { d->au = NULL; dh_aeng_dev_stop(e); return DH_E_PROVIDER; }
	if (AudioUnitSetProperty(d->au, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0, &f, sizeof f) != noErr ||
	    AudioUnitSetProperty(d->au, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0, &cb, sizeof cb) != noErr ||
	    AudioUnitInitialize(d->au) != noErr) { dh_aeng_dev_stop(e); return DH_E_PROVIDER; }
	d->initialized = 1;
	if (AudioOutputUnitStart(d->au) != noErr) { dh_aeng_dev_stop(e); return DH_E_PROVIDER; }
	d->started = 1;
	return DH_OK;
}
