// AudioHardwareSetProperty is the deprecated spelling of AudioObjectSetPropertyData
// on the system object. Only a setting of this process is written: a write of the
// default device would change the sound settings of the host.
#include <CoreAudio/CoreAudio.h>
#include <stdio.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static const AudioObjectPropertyAddress sleeping = {
	kAudioHardwarePropertySleepingIsAllowed, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMaster
};

static OSStatus get_sleeping(UInt32* value)
{
	UInt32 size = sizeof(*value);

	return AudioObjectGetPropertyData(kAudioObjectSystemObject, &sleeping, 0, NULL, &size, value);
}

int main(void)
{
	UInt32 before, after, value;

	if (get_sleeping(&before) != noErr)
	{
		printf("SKIP: the system object has no such setting\n");
		return 77;
	}

	value = !before;
	OSStatus status = AudioHardwareSetProperty(kAudioHardwarePropertySleepingIsAllowed, sizeof(value), &value);
	if (status != noErr || get_sleeping(&after) != noErr || after != value)
	{
		printf("FAIL: setting: status %d\n", (int) status);
		return 1;
	}

	// A wrong size is refused before anything is written.
	AudioDeviceID none = kAudioObjectUnknown;
	status = AudioHardwareSetProperty(kAudioHardwarePropertyDefaultOutputDevice, sizeof(none) - 1, &none);
	if (status != kAudioHardwareBadPropertySizeError)
	{
		printf("FAIL: wrong size: status %d\n", (int) status);
		return 1;
	}

	printf("PASS\n");
	return 0;
}
