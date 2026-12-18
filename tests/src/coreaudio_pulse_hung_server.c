// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// CoreAudio with a sound server that does not answer ("hung": it takes the connection and never replies) or that is gone ("refused":
// the connection is refused). A call that needs the server must come back with a result, never wait for ever: the system object answers
// that there is no default output device (kAudioObjectUnknown, no error), as on a Mac without any, or the device is there and starting
// it fails with an error status. Playing through the default output unit fails with an error status in one of its calls, and it
// does not take more than half a minute. Run it as `coreaudio_pulse_hung_server hung` and `coreaudio_pulse_hung_server refused`, each
// of which prints PASS or the failures. See pulse_hung_server.h.
#include <AudioToolbox/AudioToolbox.h>
#include <CoreAudio/CoreAudio.h>
#include "pulse_hung_server.h"

static OSStatus ioProc(AudioObjectID device, const AudioTimeStamp* now, const AudioBufferList* in, const AudioTimeStamp* inTime,
	AudioBufferList* out, const AudioTimeStamp* outTime, void* clientData)
{
	return noErr;
}

static OSStatus renderCallback(void* refCon, AudioUnitRenderActionFlags* flags, const AudioTimeStamp* time, UInt32 bus, UInt32 frames,
	AudioBufferList* data)
{
	for (UInt32 i = 0; i < data->mNumberBuffers; i++)
		memset(data->mBuffers[i].mData, 0, data->mBuffers[i].mDataByteSize);
	return noErr;
}

// Plays through the default output unit; returns the first error status of its calls, or noErr when it plays.
static OSStatus playWithOutputUnit(void)
{
	AudioComponentDescription desc = { kAudioUnitType_Output, kAudioUnitSubType_DefaultOutput, kAudioUnitManufacturer_Apple, 0, 0 };
	AudioComponent component = AudioComponentFindNext(NULL, &desc);
	AudioUnit unit = NULL;
	OSStatus status;

	if (!component)
		return -1;
	if ((status = AudioComponentInstanceNew(component, &unit)) != noErr)
		return status;

	AURenderCallbackStruct render = { renderCallback, NULL };
	status = AudioUnitSetProperty(unit, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0, &render, sizeof(render));
	if (status == noErr)
		status = AudioUnitInitialize(unit);
	if (status == noErr)
	{
		status = AudioOutputUnitStart(unit);
		if (status == noErr)
			AudioOutputUnitStop(unit);
		AudioUnitUninitialize(unit);
	}
	AudioComponentInstanceDispose(unit);
	return status;
}

int main(int argc, char** argv)
{
	const char* mode = pulseTestEnvironment(argc, argv);

	startWatchdog(90);
	const double start = now_seconds();

	AudioObjectPropertyAddress address = { kAudioHardwarePropertyDefaultOutputDevice, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMaster };
	AudioDeviceID device = 0xDEADBEEF;
	UInt32 size = sizeof(device);

	// with no working server there is no device, as on a Mac without any; where there is one, starting it must fail
	CHECK(AudioObjectGetPropertyData(kAudioObjectSystemObject, &address, 0, NULL, &size, &device) == noErr);
	printf("%s: default output device %u after %.1f s\n", mode, (unsigned) device, now_seconds() - start);
	if (device != kAudioObjectUnknown)
	{
		AudioDeviceIOProcID procID = NULL;
		OSStatus status = AudioDeviceCreateIOProcID(device, ioProc, NULL, &procID);

		if (status == noErr)
		{
			status = AudioDeviceStart(device, procID);
			printf("%s: AudioDeviceStart status %d after %.1f s\n", mode, (int) status, now_seconds() - start);
			CHECK(status != noErr);
			if (status == noErr)
				AudioDeviceStop(device, procID);
			AudioDeviceDestroyIOProcID(device, procID);
		}
	}

	// the server was found not to answer: asking again does not wait for it again
	const double again = now_seconds();
	size = sizeof(device);
	CHECK(AudioObjectGetPropertyData(kAudioObjectSystemObject, &address, 0, NULL, &size, &device) == noErr);
	CHECK(now_seconds() - again < 3);

	OSStatus unitStatus = playWithOutputUnit();
	printf("%s: output unit status %d after %.1f s\n", mode, (int) unitStatus, now_seconds() - start);
	CHECK(unitStatus != noErr);
	CHECK(now_seconds() - start < 20);

	pulseTestCleanup();
	printf(g_failures ? "FAILED\n" : "PASS\n");
	return g_failures != 0;
}
