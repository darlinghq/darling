// Copyright (C) 2026 Lubos Dolezel
//
// CoreAudio/AudioHardware.h: the deprecated AudioStreamGetProperty, AudioStreamGetPropertyInfo,
// AudioStreamSetProperty and stream property listeners answer as the AudioObject functions do.
#include <CoreAudio/CoreAudio.h>
#include <stdio.h>
#include <string.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static OSStatus listener(AudioStreamID stream, UInt32 channel, AudioDevicePropertyID property, void *client)
{
	return noErr;
}

int main(void)
{
	AudioObjectPropertyAddress address = {
		kAudioHardwarePropertyDefaultOutputDevice, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMaster
	};
	AudioObjectID device = kAudioObjectUnknown;
	UInt32 size = sizeof(device);
	OSStatus st = AudioObjectGetPropertyData(kAudioObjectSystemObject, &address, 0, NULL, &size, &device);
	if (st != noErr || device == kAudioObjectUnknown) {
		// no sound server, so no device whose streams could be asked
		printf("SKIP: no default output device (status %d)\n", (int) st);
		return 77;
	}

	AudioStreamID streams[8] = { 0 };
	address.mSelector = kAudioDevicePropertyStreams;
	address.mScope = kAudioObjectPropertyScopeOutput;
	size = sizeof(streams);
	st = AudioObjectGetPropertyData(device, &address, 0, NULL, &size, streams);
	CHECK(st == noErr && size >= sizeof(AudioStreamID));

	AudioStreamBasicDescription object, legacy;
	address.mSelector = kAudioStreamPropertyVirtualFormat;
	address.mScope = kAudioObjectPropertyScopeGlobal;
	size = sizeof(object);
	st = AudioObjectGetPropertyData(streams[0], &address, 0, NULL, &size, &object);
	CHECK(st == noErr);

	UInt32 infoSize = 0;
	Boolean writable = 0;
	st = AudioStreamGetPropertyInfo(streams[0], 0, kAudioDevicePropertyStreamFormat, &infoSize, &writable);
	CHECK(st == noErr && infoSize == sizeof(legacy) && writable);
	size = sizeof(legacy);
	memset(&legacy, 0, sizeof(legacy));
	st = AudioStreamGetProperty(streams[0], 0, kAudioDevicePropertyStreamFormat, &size, &legacy);
	CHECK(st == noErr && size == sizeof(legacy) && memcmp(&legacy, &object, sizeof(legacy)) == 0);
	st = AudioStreamSetProperty(streams[0], NULL, 0, kAudioDevicePropertyStreamFormat, sizeof(legacy), &legacy);
	CHECK(st == noErr);

	int marker;
	st = AudioStreamAddPropertyListener(streams[0], 0, kAudioDevicePropertyStreamFormat, listener, &marker);
	CHECK(st == noErr);
	st = AudioStreamRemovePropertyListener(streams[0], 0, kAudioDevicePropertyStreamFormat, listener);
	CHECK(st == noErr);

	// The formats of the stream as a list without the ranges, as programs for old systems ask for them.
	AudioStreamBasicDescription list[32];
	st = AudioStreamGetPropertyInfo(streams[0], 0, kAudioStreamPropertyPhysicalFormats, &infoSize, NULL);
	CHECK(st == noErr && infoSize >= sizeof(list[0]) && infoSize % sizeof(list[0]) == 0 && infoSize <= sizeof(list));
	size = sizeof(list);
	st = AudioStreamGetProperty(streams[0], 0, kAudioStreamPropertyPhysicalFormats, &size, list);
	CHECK(st == noErr && size == infoSize && list[0].mFormatID == legacy.mFormatID);
	size = sizeof(list);
	st = AudioStreamGetProperty(streams[0], 0, kAudioDevicePropertyStreamFormats, &size, list);
	CHECK(st == noErr && size == infoSize);

	// An object that does not exist.
	size = sizeof(legacy);
	st = AudioStreamGetProperty(0x7fff0001, 0, kAudioDevicePropertyStreamFormat, &size, &legacy);
	CHECK(st == kAudioHardwareBadObjectError);
	st = AudioStreamAddPropertyListener(0x7fff0001, 0, kAudioDevicePropertyStreamFormat, listener, &marker);
	CHECK(st == kAudioHardwareBadObjectError);

	printf(g_failures ? "FAILED (%d)\n" : "PASS\n", g_failures);
	return g_failures != 0;
}
