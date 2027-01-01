// Copyright (C) 2026 Lubos Dolezel
// Setting the default output, system output and input device through the HAL changes the defaults
// of the PipeWire server, is in effect on return and is reported to listeners. Run by
// hal_set_default.sh, which creates the sinks "PWT a" and "PWT b" and the sources "PWT mic a" and
// "PWT mic b" and makes the first of each the default.
#include <CoreAudio/CoreAudio.h>
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int failures;
static volatile int outputChanged, inputChanged;

static void check(int ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failures++;
	fflush(stdout);
}

static OSStatus listener(AudioObjectID object, UInt32 count, const AudioObjectPropertyAddress* addresses, void* data)
{
	__sync_fetch_and_add((volatile int*) data, 1);
	return noErr;
}

static AudioObjectPropertyAddress address(AudioObjectPropertySelector selector)
{
	AudioObjectPropertyAddress a = { selector, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMaster };
	return a;
}

static AudioDeviceID getDefault(AudioObjectPropertySelector selector)
{
	AudioObjectPropertyAddress a = address(selector);
	AudioDeviceID device = kAudioObjectUnknown;
	UInt32 size = sizeof(device);
	AudioObjectGetPropertyData(kAudioObjectSystemObject, &a, 0, NULL, &size, &device);
	return device;
}

static OSStatus setDefault(AudioObjectPropertySelector selector, AudioDeviceID device)
{
	AudioObjectPropertyAddress a = address(selector);
	return AudioObjectSetPropertyData(kAudioObjectSystemObject, &a, 0, NULL, sizeof(device), &device);
}

// The listed device whose name starts with `name`, or kAudioObjectUnknown.
static AudioDeviceID deviceNamed(const char* name)
{
	AudioObjectPropertyAddress a = address(kAudioHardwarePropertyDevices);
	AudioDeviceID devices[64];
	UInt32 size = sizeof(devices);
	if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &a, 0, NULL, &size, devices) != noErr)
		return kAudioObjectUnknown;
	for (UInt32 i = 0; i < size / sizeof(devices[0]); i++)
	{
		AudioObjectPropertyAddress n = address(kAudioDevicePropertyDeviceNameCFString);
		CFStringRef string = NULL;
		char buffer[256] = "";
		UInt32 stringSize = sizeof(string);
		if (AudioObjectGetPropertyData(devices[i], &n, 0, NULL, &stringSize, &string) != noErr || !string)
			continue;
		CFStringGetCString(string, buffer, sizeof(buffer), kCFStringEncodingUTF8);
		CFRelease(string);
		if (strncmp(buffer, name, strlen(name)) == 0)
			return devices[i];
	}
	return kAudioObjectUnknown;
}

static int waitFor(volatile int* counter)
{
	for (int i = 0; i < 100 && !*counter; i++)
		usleep(100000);
	return *counter > 0;
}

int main(void)
{
	AudioObjectPropertyAddress out = address(kAudioHardwarePropertyDefaultOutputDevice);
	AudioObjectPropertyAddress in = address(kAudioHardwarePropertyDefaultInputDevice);
	AudioObjectAddPropertyListener(kAudioObjectSystemObject, &out, listener, (void*) &outputChanged);
	AudioObjectAddPropertyListener(kAudioObjectSystemObject, &in, listener, (void*) &inputChanged);

	const AudioDeviceID a = deviceNamed("PWT a"), b = deviceNamed("PWT b");
	const AudioDeviceID micA = deviceNamed("PWT mic a"), micB = deviceNamed("PWT mic b");
	check(a && b && micA && micB, "the four devices are listed");
	check(getDefault(kAudioHardwarePropertyDefaultOutputDevice) == a, "output a is the default");

	Boolean settable = false;
	AudioObjectPropertyAddress system = address(kAudioHardwarePropertyDefaultSystemOutputDevice);
	check(AudioObjectIsPropertySettable(kAudioObjectSystemObject, &out, &settable) == noErr && settable
		&& AudioObjectIsPropertySettable(kAudioObjectSystemObject, &in, &settable) == noErr && settable
		&& AudioObjectIsPropertySettable(kAudioObjectSystemObject, &system, &settable) == noErr && settable,
		"the three default devices are settable");

	check(setDefault(kAudioHardwarePropertyDefaultOutputDevice, b) == noErr, "set default output b");
	check(getDefault(kAudioHardwarePropertyDefaultOutputDevice) == b, "it is the default on return");
	check(waitFor(&outputChanged), "and reported");

	check(setDefault(kAudioHardwarePropertyDefaultInputDevice, micB) == noErr, "set default input mic b");
	check(getDefault(kAudioHardwarePropertyDefaultInputDevice) == micB, "it is the default on return");
	check(waitFor(&inputChanged), "and reported");

	check(setDefault(kAudioHardwarePropertyDefaultOutputDevice, micA) == kAudioHardwareIllegalOperationError,
		"a source cannot be the default output");
	check(setDefault(kAudioHardwarePropertyDefaultOutputDevice, 0x7fff) == kAudioHardwareBadObjectError,
		"an unknown ID is rejected");
	UInt16 small = 0;
	check(AudioObjectSetPropertyData(kAudioObjectSystemObject, &out, 0, NULL, sizeof(small), &small)
		== kAudioHardwareBadPropertySizeError, "a wrong size is rejected");
	check(getDefault(kAudioHardwarePropertyDefaultOutputDevice) == b, "the failed calls changed nothing");

	check(setDefault(kAudioHardwarePropertyDefaultOutputDevice, a) == noErr
		&& getDefault(kAudioHardwarePropertyDefaultOutputDevice) == a, "back to output a");
	check(setDefault(kAudioHardwarePropertyDefaultSystemOutputDevice, b) == noErr
		&& getDefault(kAudioHardwarePropertyDefaultSystemOutputDevice) == b, "set default system output b");

	printf("%s\n", failures ? "FAILED" : "OK");
	return failures != 0;
}
