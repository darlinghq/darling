// CFLAGS: -framework CoreAudio
#include <CoreAudio/CoreAudio.h>
#include <stdio.h>
#include <stdlib.h>

static int g_failures;

#define CHECK(cond) do { \
	if (!(cond)) { \
		printf("FAIL line %d: %s\n", __LINE__, #cond); \
		g_failures++; \
	} \
} while (0)

static void checkDeviceStreamsBad(AudioDeviceID dev)
{
	AudioObjectPropertyAddress addr = {
		kAudioDevicePropertyStreams,
		kAudioObjectPropertyScopeGlobal,
		kAudioObjectPropertyElementMain
	};
	UInt32 size = 0;
	if (AudioObjectGetPropertyDataSize(dev, &addr, 0, NULL, &size) != kAudioHardwareNoError || size < sizeof(AudioStreamID))
		return;

	AudioStreamID* streams = malloc(size);
	CHECK(streams != NULL);
	if (!streams)
		return;

	OSStatus st = AudioObjectGetPropertyData(dev, &addr, 0, NULL, &size, streams);
	CHECK(st == kAudioHardwareNoError);
	if (st == kAudioHardwareNoError)
	{
		UInt32 count = size / sizeof(AudioStreamID);
		for (UInt32 i = 0; i < count; i++)
		{
			CHECK(AudioDeviceDuck(streams[i], 0.5f, NULL, 0.0f) == kAudioHardwareBadDeviceError);
		}
	}
	free(streams);
}

int main(void)
{
	AudioTimeStamp ts = {0};

	CHECK(AudioDeviceDuck(kAudioObjectUnknown, 0.5f, NULL, 0.0f) == kAudioHardwareBadDeviceError);
	CHECK(AudioDeviceDuck(kAudioObjectSystemObject, 0.5f, NULL, 0.0f) == kAudioHardwareBadDeviceError);
	CHECK(AudioDeviceDuck(999999, 0.5f, NULL, 0.0f) == kAudioHardwareBadDeviceError);
	CHECK(AudioDeviceDuck(0x44410002u, 0.5f, NULL, 0.0f) == kAudioHardwareBadDeviceError);
	CHECK(AudioDeviceDuck(0x44570002u, 0.5f, NULL, 0.0f) == kAudioHardwareBadDeviceError);

	// Check default output device and any enumerated devices.
	AudioObjectPropertyAddress defaultOutAddr = {
		kAudioHardwarePropertyDefaultOutputDevice,
		kAudioObjectPropertyScopeGlobal,
		kAudioObjectPropertyElementMain
	};
	AudioDeviceID defaultOut = kAudioObjectUnknown;
	UInt32 size = sizeof(defaultOut);
	if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &defaultOutAddr, 0, NULL, &size, &defaultOut) == kAudioHardwareNoError
		&& defaultOut != kAudioObjectUnknown)
	{
		CHECK(AudioDeviceDuck(defaultOut, 0.25f, NULL, 0.0f) == kAudioHardwareUnsupportedOperationError);
		CHECK(AudioDeviceDuck(defaultOut, 0.25f, &ts, 0.1f) == kAudioHardwareUnsupportedOperationError);
		checkDeviceStreamsBad(defaultOut);
	}

	AudioObjectPropertyAddress devicesAddr = {
		kAudioHardwarePropertyDevices,
		kAudioObjectPropertyScopeGlobal,
		kAudioObjectPropertyElementMain
	};
	size = 0;
	OSStatus devicesSizeStatus = AudioObjectGetPropertyDataSize(kAudioObjectSystemObject, &devicesAddr, 0, NULL, &size);
	CHECK(devicesSizeStatus == kAudioHardwareNoError);
	if (devicesSizeStatus == kAudioHardwareNoError && size >= sizeof(AudioDeviceID))
	{
		AudioDeviceID* devices = malloc(size);
		CHECK(devices != NULL);
		if (devices)
		{
			OSStatus devicesStatus = AudioObjectGetPropertyData(kAudioObjectSystemObject, &devicesAddr, 0, NULL, &size, devices);
			CHECK(devicesStatus == kAudioHardwareNoError);
			if (devicesStatus == kAudioHardwareNoError)
			{
				UInt32 count = size / sizeof(AudioDeviceID);
				for (UInt32 i = 0; i < count; i++)
				{
					CHECK(AudioDeviceDuck(devices[i], 0.25f, NULL, 0.0f) == kAudioHardwareUnsupportedOperationError);
					CHECK(AudioDeviceDuck(devices[i], 0.25f, &ts, 0.1f) == kAudioHardwareUnsupportedOperationError);
					checkDeviceStreamsBad(devices[i]);
				}
			}
			free(devices);
		}
	}

	printf(g_failures ? "FAILED\n" : "PASS\n");
	return g_failures != 0;
}
