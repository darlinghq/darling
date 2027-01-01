// Copyright (C) 2027 Lubos Dolezel
//
// The IO size of an output device in frames (kAudioDevicePropertyBufferFrameSize) and in bytes
// (kAudioDevicePropertyBufferSize): a size outside the range of the device gives the nearest one in it, and bytes that are
// no whole number of frames are rounded down, both without an error. As observed on macOS 27.3, arm64.
// Exits with 77 where there is no output device.
#include <CoreAudio/CoreAudio.h>
#include <stdio.h>

#ifndef kAudioDevicePropertyBufferSize
#define kAudioDevicePropertyBufferSize 'bsiz'
#endif

static int failures;
static AudioObjectID device;

static UInt32 get(AudioObjectPropertySelector selector)
{
	AudioObjectPropertyAddress address = { selector, kAudioObjectPropertyScopeOutput, 0 };
	UInt32 value = 0, size = sizeof(value);
	OSStatus status = AudioObjectGetPropertyData(device, &address, 0, NULL, &size, &value);
	if (status != 0) {
		printf("FAIL get %.4s: %d\n", (const char *)&selector, (int)status);
		failures++;
	}
	return value;
}

static void set(AudioObjectPropertySelector selector, UInt32 value, UInt32 frames)
{
	AudioObjectPropertyAddress address = { selector, kAudioObjectPropertyScopeOutput, 0 };
	OSStatus status = AudioObjectSetPropertyData(device, &address, 0, NULL, sizeof(value), &value);
	UInt32 now = get(kAudioDevicePropertyBufferFrameSize);
	int good = status == 0 && now == frames;
	printf("%s %s %u: status %d, %u frames (expected %u)\n", good ? "PASS" : "FAIL",
		selector == kAudioDevicePropertyBufferSize ? "bytes" : "frames", (unsigned)value, (int)status, (unsigned)now, (unsigned)frames);
	failures += !good;
}

int main(void)
{
	AudioObjectPropertyAddress address = { kAudioHardwarePropertyDefaultOutputDevice, kAudioObjectPropertyScopeGlobal, 0 };
	UInt32 size = sizeof(device);
	if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &address, 0, NULL, &size, &device) != 0 || device == 0) {
		printf("SKIP: no output device\n");
		return 77;
	}
	AudioValueRange range = { 0, 0 };
	address = (AudioObjectPropertyAddress){ kAudioDevicePropertyBufferFrameSizeRange, kAudioObjectPropertyScopeOutput, 0 };
	size = sizeof(range);
	if (AudioObjectGetPropertyData(device, &address, 0, NULL, &size, &range) != 0 || range.mMinimum < 1) {
		printf("FAIL no range\n");
		return 1;
	}
	UInt32 least = range.mMinimum, most = range.mMaximum;
	UInt32 old = get(kAudioDevicePropertyBufferFrameSize), frame = get(kAudioDevicePropertyBufferSize) / old;
	printf("%u to %u frames of %u bytes\n", (unsigned)least, (unsigned)most, (unsigned)frame);

	set(kAudioDevicePropertyBufferFrameSize, 512, 512);
	set(kAudioDevicePropertyBufferFrameSize, most, most);
	set(kAudioDevicePropertyBufferFrameSize, most + 1, most);
	set(kAudioDevicePropertyBufferFrameSize, 100000, most);
	set(kAudioDevicePropertyBufferFrameSize, least, least);
	set(kAudioDevicePropertyBufferFrameSize, least - 1, least);
	set(kAudioDevicePropertyBufferFrameSize, 0, least);

	set(kAudioDevicePropertyBufferSize, 512 * frame, 512);
	set(kAudioDevicePropertyBufferSize, 512 * frame + 1, 512);
	set(kAudioDevicePropertyBufferSize, 513 * frame - 1, 512);
	set(kAudioDevicePropertyBufferSize, (most + 1) * frame, most);
	set(kAudioDevicePropertyBufferSize, 0, least);
	if (get(kAudioDevicePropertyBufferSize) != least * frame) {
		printf("FAIL the bytes do not follow the frames\n");
		failures++;
	}

	set(kAudioDevicePropertyBufferFrameSize, old, old);
	printf(failures ? "%d FAILED\n" : "ALL PASSED\n", failures);
	return failures != 0;
}
