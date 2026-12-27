// Copyright (C) 2026 Lubos Dolezel
// The CoreAudio HAL follows the devices and default devices of the PipeWire server while the
// process runs, and tells its property listeners. Run by hal_hotplug.sh, which changes the
// server whenever this program prints a READY line:
//   READY add      it creates the sink "PWT hotplug sink"
//   READY default  it makes that sink the default output
//   READY remove   it removes it again
#include <CoreAudio/CoreAudio.h>
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int failures;
static volatile int devicesChanged, defaultChanged, systemDefaultChanged, aliveChanged;

static void check(int ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failures++;
	fflush(stdout);
}

static OSStatus listener(AudioObjectID object, UInt32 count, const AudioObjectPropertyAddress* addresses, void* data)
{
	for (UInt32 i = 0; i < count; i++)
		__sync_fetch_and_add((volatile int*) data, 1);
	return noErr;
}

static OSStatus get(AudioObjectID object, AudioObjectPropertySelector selector, AudioObjectPropertyScope scope,
	UInt32* size, void* out)
{
	AudioObjectPropertyAddress address = { selector, scope, kAudioObjectPropertyElementMaster };
	return AudioObjectGetPropertyData(object, &address, 0, NULL, size, out);
}

static OSStatus listen(AudioObjectID object, AudioObjectPropertySelector selector, volatile int* counter)
{
	AudioObjectPropertyAddress address = { selector, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMaster };
	return AudioObjectAddPropertyListener(object, &address, listener, (void*) counter);
}

static UInt32 value(AudioObjectID object, AudioObjectPropertySelector selector)
{
	UInt32 result = 0, size = sizeof(result);
	if (get(object, selector, kAudioObjectPropertyScopeGlobal, &size, &result) != noErr)
		return 0xffffffffu;
	return result;
}

// The listed device whose name starts with `name`, or kAudioObjectUnknown.
static AudioDeviceID deviceNamed(const char* name)
{
	AudioDeviceID devices[64];
	UInt32 size = sizeof(devices);
	if (get(kAudioObjectSystemObject, kAudioHardwarePropertyDevices, kAudioObjectPropertyScopeGlobal, &size, devices) != noErr)
		return kAudioObjectUnknown;
	for (UInt32 i = 0; i < size / sizeof(devices[0]); i++)
	{
		CFStringRef string = NULL;
		char buffer[256] = "";
		UInt32 stringSize = sizeof(string);
		if (get(devices[i], kAudioObjectPropertyName, kAudioObjectPropertyScopeGlobal, &stringSize, &string) != noErr || !string)
		{
			stringSize = sizeof(string);
			if (get(devices[i], kAudioDevicePropertyDeviceNameCFString, kAudioObjectPropertyScopeGlobal, &stringSize, &string) != noErr || !string)
				continue;
		}
		CFStringGetCString(string, buffer, sizeof(buffer), kCFStringEncodingUTF8);
		CFRelease(string);
		if (strncmp(buffer, name, strlen(name)) == 0)
			return devices[i];
	}
	return kAudioObjectUnknown;
}

static int waitFor(volatile int* counter)
{
	for (int i = 0; i < 300 && !*counter; i++)
		usleep(100000);
	usleep(300000); // the rest of the changes of the same step
	return *counter > 0;
}

static void ready(const char* step)
{
	devicesChanged = defaultChanged = systemDefaultChanged = aliveChanged = 0;
	printf("READY %s\n", step);
	fflush(stdout);
}

static OSStatus silence(AudioObjectID device, const AudioTimeStamp* now, const AudioBufferList* in,
	const AudioTimeStamp* inTime, AudioBufferList* out, const AudioTimeStamp* outTime, void* data)
{
	return noErr;
}

int main(void)
{
	const char* name = "PWT hotplug sink";
	check(listen(kAudioObjectSystemObject, kAudioHardwarePropertyDevices, &devicesChanged) == noErr
		&& listen(kAudioObjectSystemObject, kAudioHardwarePropertyDefaultOutputDevice, &defaultChanged) == noErr
		&& listen(kAudioObjectSystemObject, kAudioHardwarePropertyDefaultSystemOutputDevice, &systemDefaultChanged) == noErr,
		"listeners added");
	const AudioDeviceID first = value(kAudioObjectSystemObject, kAudioHardwarePropertyDefaultOutputDevice);
	check(first != kAudioObjectUnknown, "there is a default output");
	check(deviceNamed(name) == kAudioObjectUnknown, "the hotplug sink is not there yet");
	sleep(1);

	ready("add");
	check(waitFor(&devicesChanged), "kAudioHardwarePropertyDevices reported for the new sink");
	const AudioDeviceID added = deviceNamed(name);
	check(added != kAudioObjectUnknown && added != first, "the new sink is listed");
	check(value(added, kAudioDevicePropertyDeviceIsAlive) == 1, "it is alive");
	check(listen(added, kAudioDevicePropertyDeviceIsAlive, &aliveChanged) == noErr, "alive listener added");

	ready("default");
	check(waitFor(&defaultChanged), "kAudioHardwarePropertyDefaultOutputDevice reported");
	check(systemDefaultChanged > 0, "kAudioHardwarePropertyDefaultSystemOutputDevice reported");
	check(value(kAudioObjectSystemObject, kAudioHardwarePropertyDefaultOutputDevice) == added, "the new sink is the default");

	ready("remove");
	check(waitFor(&aliveChanged), "kAudioDevicePropertyDeviceIsAlive reported");
	check(devicesChanged > 0, "kAudioHardwarePropertyDevices reported for the removal");
	check(defaultChanged > 0, "the default changed back and was reported");
	check(value(added, kAudioDevicePropertyDeviceIsAlive) == 0, "the removed device is not alive");
	check(deviceNamed(name) == kAudioObjectUnknown, "it is no longer listed");
	check(value(kAudioObjectSystemObject, kAudioHardwarePropertyDefaultOutputDevice) == first, "the old default is back");
	AudioDeviceIOProcID proc = NULL;
	check(AudioDeviceCreateIOProcID(added, silence, NULL, &proc) == noErr
		&& AudioDeviceStart(added, proc) == kAudioHardwareBadDeviceError, "the removed device cannot be started");

	ready("add");
	check(waitFor(&devicesChanged), "the sink added again is reported");
	const AudioDeviceID again = deviceNamed(name);
	check(again != kAudioObjectUnknown && again != added, "it is a new device with a new ID");
	ready("remove");
	check(waitFor(&devicesChanged), "and its removal");

	printf("%s\n", failures ? "FAILED" : "OK");
	return failures != 0;
}
