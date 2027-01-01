// CFLAGS: -framework Foundation -framework AVFAudio -framework CoreAudio
// Copyright (C) 2026 Lubos Dolezel
//
// AVAudioSession's route follows the system's default devices (Core Audio): the current route has the default
// input and output, each with the device's name and UID, and the available inputs are the inputs of the route.
// A preferred input must be one of the available inputs. Prints PASS, or FAIL lines with a non-zero exit status.
#import <Foundation/Foundation.h>
#import <AVFAudio/AVFAudio.h>
#import <CoreAudio/CoreAudio.h>
#include <stdio.h>

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

static AudioObjectID defaultDevice(AudioObjectPropertySelector selector)
{
	AudioObjectPropertyAddress address = { selector, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain };
	AudioObjectID device = kAudioObjectUnknown;
	UInt32 size = sizeof(device);
	if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &address, 0, NULL, &size, &device) != noErr)
		return kAudioObjectUnknown;
	return device;
}

static NSString *deviceUID(AudioObjectID device)
{
	AudioObjectPropertyAddress address = { kAudioDevicePropertyDeviceUID, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain };
	CFStringRef uid = NULL;
	UInt32 size = sizeof(uid);
	if (AudioObjectGetPropertyData(device, &address, 0, NULL, &size, &uid) != noErr || !uid)
		return nil;
	return [(NSString *)uid autorelease];
}

int main(void)
{
	@autoreleasepool {
		AVAudioSession *session = [AVAudioSession sharedInstance];
		AVAudioSessionRouteDescription *route = session.currentRoute;
		CHECK(route != nil);

		AudioObjectID output = defaultDevice(kAudioHardwarePropertyDefaultOutputDevice);
		if (output == kAudioObjectUnknown) {
			CHECK(route.outputs.count == 0);
		} else {
			CHECK(route.outputs.count == 1);
			AVAudioSessionPortDescription *port = route.outputs.firstObject;
			CHECK(port.portType.length > 0);
			CHECK(port.portName != nil);
			NSString *uid = deviceUID(output);
			CHECK(uid == nil || [port.UID isEqualToString: uid]);
			CHECK(port.dataSources == nil);
			CHECK([port setPreferredDataSource: nil error: NULL]);
		}

		AudioObjectID input = defaultDevice(kAudioHardwarePropertyDefaultInputDevice);
		NSArray *available = session.availableInputs;
		CHECK(available.count == route.inputs.count);
		CHECK(session.isInputAvailable == (input != kAudioObjectUnknown));
		if (input != kAudioObjectUnknown) {
			CHECK(route.inputs.count == 1);
			CHECK([available.firstObject isEqual: route.inputs.firstObject]);
			CHECK([session setPreferredInput: available.firstObject error: NULL]);
			CHECK([session.preferredInput isEqual: available.firstObject]);
		}
		CHECK([session setPreferredInput: nil error: NULL]);
		CHECK(session.preferredInput == nil);

		CHECK([AVAudioSessionPortHeadsetMic isKindOfClass: [NSString class]]);
	}
	if (failures)
		return 1;
	printf("PASS\n");
	return 0;
}
