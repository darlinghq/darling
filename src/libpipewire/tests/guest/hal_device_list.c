// Copyright (C) 2026 Darling Developers
// The CoreAudio HAL must expose the PipeWire server's sinks and sources as
// devices, with their real channel counts, instead of only role placeholders.
//
//   hal_device_list <sink name> <channels> [duplex name]
//                                            checks the named sink is listed,
//                                            has the expected channel count,
//                                            is the default output and can be
//                                            found by its UID; an Audio/Duplex node,
//                                            if named, is one output and one input device
//
// The UID of a server device is opaque to clients; the test obtains it by
// reading the device properties and then feeds it back through the documented
// UID translation property. It does not assume a particular UID spelling.
#include <CoreAudio/CoreAudio.h>
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

static void fail(const char* what)
{
	printf("FAIL: %s\n", what);
	failures++;
}

static OSStatus get(AudioObjectID object, AudioObjectPropertySelector selector,
	AudioObjectPropertyScope scope, UInt32 size, void* out)
{
	AudioObjectPropertyAddress address = { selector, scope, kAudioObjectPropertyElementMaster };
	return AudioObjectGetPropertyData(object, &address, 0, NULL, &size, out);
}

static char* copyStringProperty(AudioObjectID object, AudioObjectPropertySelector selector)
{
	CFStringRef string = NULL;
	UInt32 size = sizeof(string);
	if (get(object, selector, kAudioObjectPropertyScopeGlobal, size, &string) != noErr || !string)
		return NULL;
	CFIndex length = CFStringGetLength(string);
	CFIndex capacity = CFStringGetMaximumSizeForEncoding(length, kCFStringEncodingUTF8) + 1;
	char* result = malloc((size_t) capacity);
	if (!result || !CFStringGetCString(string, result, capacity, kCFStringEncodingUTF8))
	{
		free(result);
		result = NULL;
	}
	CFRelease(string);
	return result;
}

int main(int argc, char** argv)
{
	if (argc < 3)
	{
		printf("usage: hal_device_list <sink name> <channels>\n");
		return 2;
	}
	const char* sinkName = argv[1];
	const unsigned expectedChannels = (unsigned) strtoul(argv[2], NULL, 10);

	UInt32 size = 0;
	if (get(kAudioObjectSystemObject, kAudioHardwarePropertyDevices,
		kAudioObjectPropertyScopeGlobal, 0, NULL) != noErr)
	{
		fail("cannot size the device list");
		printf("FAILED\n");
		return 1;
	}
	AudioObjectPropertyAddress devicesAddress = { kAudioHardwarePropertyDevices,
		kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMaster };
	AudioObjectGetPropertyDataSize(kAudioObjectSystemObject, &devicesAddress, 0, NULL, &size);
	AudioDeviceID* devices = calloc(size / sizeof(*devices) + 1, sizeof(*devices));
	if (!devices || size < sizeof(*devices)
		|| get(kAudioObjectSystemObject, kAudioHardwarePropertyDevices,
			kAudioObjectPropertyScopeGlobal, size, devices) != noErr)
	{
		fail("cannot read the device list");
		printf("FAILED\n");
		return 1;
	}
	const UInt32 count = size / sizeof(*devices);
	printf("devices %u\n", (unsigned) count);
	if (count < 1)
		fail("no audio devices are in the device list");

	AudioDeviceID found = kAudioObjectUnknown;
	char* foundUID = NULL;
	for (UInt32 i = 0; i < count; i++)
	{
		char* name = copyStringProperty(devices[i], kAudioDevicePropertyDeviceNameCFString);
		char* uid = copyStringProperty(devices[i], kAudioDevicePropertyDeviceUID);
		AudioStreamBasicDescription format = {};
		OSStatus status = get(devices[i], kAudioDevicePropertyStreamFormat,
			kAudioObjectPropertyScopeOutput, sizeof(format), &format);
		printf("  device %u name=%s uid=%s channels=%u format_status=%d\n",
			(unsigned) devices[i], name ? name : "?", uid ? uid : "?",
			(unsigned) format.mChannelsPerFrame, (int) status);
		// The name of the PipeWire node is part of its CoreAudio device name.
		if (name && strstr(name, sinkName))
		{
			found = devices[i];
			free(foundUID);
			foundUID = uid;
			uid = NULL;
		}
		else
		{
			free(uid);
		}
		free(name);
	}
	if (found == kAudioObjectUnknown)
		fail("no device for the server sink");

	if (found != kAudioObjectUnknown && foundUID)
	{
		// The UID is what an application stores to find its device again after the server
		// restarts, so it is built from the node name, not from the server's global id.
		char expected[256];
		snprintf(expected, sizeof(expected), "PipeWire:%s", sinkName);
		if (strcmp(foundUID, expected) != 0)
			fail("the device UID is not derived from the node name");
		AudioObjectPropertyAddress translation = { kAudioHardwarePropertyTranslateUIDToDevice,
			kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMaster };
		CFStringRef uidString = CFStringCreateWithCString(NULL, foundUID, kCFStringEncodingUTF8);
		AudioDeviceID translated = kAudioObjectUnknown;
		UInt32 translatedSize = sizeof(translated);
		OSStatus status = AudioObjectGetPropertyData(kAudioObjectSystemObject, &translation,
			sizeof(uidString), &uidString, &translatedSize, &translated);
		printf("translated %s -> %u status %d\n", foundUID, (unsigned) translated, (int) status);
		if (status != noErr || translated != found)
			fail("the device UID does not translate back to the device");
		CFRelease(uidString);
	}

	if (argc > 3)
	{
		int outputs = 0, inputs = 0;
		for (UInt32 i = 0; i < count; i++)
		{
			char* name = copyStringProperty(devices[i], kAudioDevicePropertyDeviceNameCFString);
			if (name && strstr(name, argv[3]))
			{
				struct { AudioBufferList list; AudioBuffer more[7]; } config = {};
				if (get(devices[i], kAudioDevicePropertyStreamConfiguration, kAudioDevicePropertyScopeOutput,
					sizeof(config), &config) == noErr && config.list.mNumberBuffers)
					outputs++;
				if (get(devices[i], kAudioDevicePropertyStreamConfiguration, kAudioDevicePropertyScopeInput,
					sizeof(config), &config) == noErr && config.list.mNumberBuffers)
					inputs++;
			}
			free(name);
		}
		if (outputs != 1 || inputs != 1)
			fail("the duplex node is not one output and one input device");
	}

	AudioDeviceID output = kAudioObjectUnknown;
	if (get(kAudioObjectSystemObject, kAudioHardwarePropertyDefaultOutputDevice,
		kAudioObjectPropertyScopeGlobal, sizeof(output), &output) != noErr)
		fail("cannot read the default output device");
	printf("default output %u\n", (unsigned) output);
	if (found != kAudioObjectUnknown && output != found)
		fail("the default output is not the server sink");

	if (found != kAudioObjectUnknown)
	{
		AudioStreamBasicDescription format = {};
		if (get(found, kAudioDevicePropertyStreamFormat, kAudioObjectPropertyScopeOutput,
			sizeof(format), &format) != noErr)
			fail("cannot read the sink format");
		printf("sink channels %u (expected %u)\n", (unsigned) format.mChannelsPerFrame, expectedChannels);
		if (format.mChannelsPerFrame != expectedChannels)
			fail("the sink has the wrong channel count");

		// Applications (and System Settings' Sound pane) take the channel count from the stream
		// configuration and leave out a device that has none.
		struct { AudioBufferList list; AudioBuffer more[7]; } config = {};
		if (get(found, kAudioDevicePropertyStreamConfiguration, kAudioDevicePropertyScopeOutput,
			sizeof(config), &config) != noErr || config.list.mNumberBuffers != 1
			|| config.list.mBuffers[0].mNumberChannels != expectedChannels)
			fail("the sink has the wrong output stream configuration");
		if (get(found, kAudioDevicePropertyStreamConfiguration, kAudioDevicePropertyScopeInput,
			sizeof(config), &config) != noErr || config.list.mNumberBuffers != 0)
			fail("the sink has input streams");
		UInt32 canBeDefault = 0;
		if (get(found, kAudioDevicePropertyDeviceCanBeDefaultDevice, kAudioDevicePropertyScopeOutput,
			sizeof(canBeDefault), &canBeDefault) != noErr || canBeDefault != 1)
			fail("the sink cannot be the default device");
		UInt32 transport = 1;
		if (get(found, kAudioDevicePropertyTransportType, kAudioObjectPropertyScopeGlobal,
			sizeof(transport), &transport) != noErr)
			fail("cannot read the transport type");
	}

	free(foundUID);
	free(devices);
	printf(failures ? "FAILED\n" : "PASS\n");
	return failures != 0;
}
