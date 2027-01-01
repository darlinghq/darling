// Copyright (C) 2026 Lubos Dolezel
//
// AudioDeviceAddPropertyListener registers for one channel and section of a device
// (CoreAudio/AudioHardwareDeprecated.h): a change of the volume of channel 1 of the
// default output is not told to the listeners of channel 2, of the main channel or
// of the input section. Needs an output device with a volume of its own per channel.
#include <CoreAudio/CoreAudio.h>
#include <stdio.h>
#include <unistd.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static volatile int g_calls[4];

static OSStatus listener(AudioDeviceID device, UInt32 channel, Boolean isInput,
		AudioDevicePropertyID property, void* clientData)
{
	__sync_add_and_fetch(&g_calls[(long) clientData], 1);
	return noErr;
}

static OSStatus volume(AudioDeviceID device, UInt32 element, Float32* value, int set)
{
	AudioObjectPropertyAddress address = { kAudioDevicePropertyVolumeScalar, kAudioDevicePropertyScopeOutput, element };
	UInt32 size = sizeof(*value);
	if (set)
		return AudioObjectSetPropertyData(device, &address, 0, NULL, size, value);
	return AudioObjectGetPropertyData(device, &address, 0, NULL, &size, value);
}

// Listeners 0..3: (channel 1, output), (channel 2, output), (main, output), (channel 1, input).
static const UInt32 g_channels[4] = { 1, 2, 0, 1 };
static const Boolean g_inputs[4] = { 0, 0, 0, 1 };

int main(void)
{
	AudioObjectPropertyAddress address = {
		kAudioHardwarePropertyDefaultOutputDevice, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMaster
	};
	AudioDeviceID device = kAudioObjectUnknown;
	UInt32 size = sizeof(device);
	Float32 before1, before2, main0, value, other;
	int failures = 0;
	long i;

	if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &address, 0, NULL, &size, &device) != noErr
			|| device == kAudioObjectUnknown
			|| volume(device, 1, &before1, 0) != noErr || volume(device, 2, &before2, 0) != noErr)
	{
		printf("SKIP: no output device with channel volumes\n");
		return 77;
	}

	value = 0.6f;
	main0 = value;
	volume(device, 0, &main0, 1);
	sleep(1);

	for (i = 0; i < 4; i++)
		AudioDeviceAddPropertyListener(device, g_channels[i], g_inputs[i], kAudioDevicePropertyVolumeScalar, listener, (void*) i);
	sleep(1);
	for (i = 0; i < 4; i++)
		g_calls[i] = 0;

	value = 0.3f;
	volume(device, 1, &value, 1);
	sleep(2);
	volume(device, 2, &other, 0);

	// The listeners share one function, so one removal per channel and section.
	for (i = 0; i < 4; i++)
		AudioDeviceRemovePropertyListener(device, g_channels[i], g_inputs[i], kAudioDevicePropertyVolumeScalar, listener);
	volume(device, 1, &before1, 1);
	volume(device, 2, &before2, 1);

	if (other < 0.5f)
	{
		printf("SKIP: the channels of this device have no volume of their own\n");
		return 77;
	}
	printf("calls: ch1 %d ch2 %d main %d input %d\n", g_calls[0], g_calls[1], g_calls[2], g_calls[3]);
	if (!g_calls[0] || g_calls[1] || g_calls[2] || g_calls[3])
		failures++;
	printf(failures ? "FAILED\n" : "PASS\n");
	return failures ? 1 : 0;
}
