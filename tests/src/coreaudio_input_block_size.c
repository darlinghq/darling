/*
 * Every call of an IOProc of an input device brings kAudioDevicePropertyBufferFrameSize frames, unless the device has
 * the property kAudioDevicePropertyUsesVariableBufferFrameSizes, and the sample times follow each other without gaps.
 * Clients render into buffers they made for that size once.
 *
 * Records silently from the default input device; skipped (77) where there is none, and where the run names no sound server of its
 * own (private_sound_input.h; --real-microphone records from the real one).
 *
 * Copyright (C) 2026 Lubos Dolezel
 */
#include <CoreAudio/CoreAudio.h>
#include <stdio.h>
#include <unistd.h>
#include "private_sound_input.h"

#ifndef kAudioDevicePropertyUsesVariableBufferFrameSizes
#define kAudioDevicePropertyUsesVariableBufferFrameSizes 'vfsz'
#endif

static UInt32 bytes_per_frame, expected;
static volatile int calls, wrong_size, wrong_time, backwards;
static volatile UInt32 last_wrong;
static Float64 next_sample;
static UInt64 last_host;

static OSStatus io_proc(AudioObjectID device, const AudioTimeStamp *now, const AudioBufferList *input,
	const AudioTimeStamp *time, AudioBufferList *output, const AudioTimeStamp *output_time, void *data)
{
	(void)device; (void)now; (void)output; (void)output_time; (void)data;
	if (!input || !input->mNumberBuffers)
		return 0;
	UInt32 frames = input->mBuffers[0].mDataByteSize / bytes_per_frame;
	if (frames != expected) {
		wrong_size++;
		last_wrong = frames;
	}
	if (calls && time->mSampleTime != next_sample)
		wrong_time++;
	if (calls && time->mHostTime <= last_host)
		backwards++;
	next_sample = time->mSampleTime + frames;
	last_host = time->mHostTime;
	calls++;
	return 0;
}

static OSStatus get(AudioObjectID object, UInt32 selector, UInt32 scope, UInt32 size, void *value)
{
	AudioObjectPropertyAddress address = { selector, scope, 0 };
	return AudioObjectGetPropertyData(object, &address, 0, NULL, &size, value);
}

int main(int argc, char **argv)
{
	if (!sound_input_allowed(argc, (const char *const *)argv))
		return SOUND_INPUT_SKIP;
	AudioObjectID device = 0;
	if (get(kAudioObjectSystemObject, kAudioHardwarePropertyDefaultInputDevice, kAudioObjectPropertyScopeGlobal,
		sizeof device, &device) || !device) {
		printf("SKIP no input device\n");
		return 77;
	}
	AudioObjectPropertyAddress variable = { kAudioDevicePropertyUsesVariableBufferFrameSizes, kAudioObjectPropertyScopeGlobal, 0 };
	if (AudioObjectHasProperty(device, &variable)) {
		printf("SKIP the buffer size varies\n");
		return 77;
	}
	AudioStreamBasicDescription format;
	if (get(device, kAudioDevicePropertyStreamFormat, kAudioObjectPropertyScopeInput, sizeof format, &format) || !format.mBytesPerFrame) {
		printf("SKIP no input format\n");
		return 77;
	}
	bytes_per_frame = format.mBytesPerFrame;

	const UInt32 sizes[] = { 0, 480, 1024 };
	int failures = 0;
	for (int i = 0; i < 3; i++) {
		AudioObjectPropertyAddress address = { kAudioDevicePropertyBufferFrameSize, kAudioObjectPropertyScopeInput, 0 };
		if (sizes[i] && AudioObjectSetPropertyData(device, &address, 0, NULL, sizeof sizes[i], &sizes[i]))
			continue;
		if (get(device, kAudioDevicePropertyBufferFrameSize, kAudioObjectPropertyScopeInput, sizeof expected, &expected)) {
			printf("FAIL no buffer size\n");
			return 1;
		}
		calls = wrong_size = wrong_time = backwards = 0;
		AudioDeviceIOProcID proc = NULL;
		if (AudioDeviceCreateIOProcID(device, io_proc, NULL, &proc) || AudioDeviceStart(device, proc)) {
			printf("SKIP the device does not start\n");
			return 77;
		}
		sleep(2);
		AudioDeviceStop(device, proc);
		AudioDeviceDestroyIOProcID(device, proc);
		int ok = calls > 0 && !wrong_size && !wrong_time && !backwards;
		printf("%s buffers of %u frames: %d calls, %d of another size (last %u), %d gaps, %d host times not later\n",
			ok ? "PASS" : "FAIL", (unsigned)expected, calls, wrong_size, (unsigned)last_wrong, wrong_time, backwards);
		failures += !ok;
	}
	return failures != 0;
}
