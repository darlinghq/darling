// Copyright (C) 2026 Darling contributors
//
// None of the pointers an IOProc is called with is NULL (AudioDeviceIOProc): for a device without input
// streams the input list has no buffers and the input time stamp is zeroed. Plays a moment of silence on the
// default output device.
#include "hal_test.h"
#include <unistd.h>

static volatile int calls, nullArguments, inputBuffers, inputTimeSet, clientDataWrong;

static OSStatus ioProc(AudioObjectID device, const AudioTimeStamp* now, const AudioBufferList* input, const AudioTimeStamp* inputTime,
	AudioBufferList* output, const AudioTimeStamp* outputTime, void* clientData)
{
	if (!now || !input || !inputTime || !output || !outputTime)
		nullArguments++;
	if (input && input->mNumberBuffers)
		inputBuffers++;
	if (inputTime && (inputTime->mFlags || inputTime->mHostTime || inputTime->mSampleTime))
		inputTimeSet++;
	if (clientData != &calls)
		clientDataWrong++;
	for (UInt32 i = 0; output && i < output->mNumberBuffers; i++)
		memset(output->mBuffers[i].mData, 0, output->mBuffers[i].mDataByteSize);
	calls++;
	return noErr;
}

int main(void)
{
	AudioDeviceID device = kAudioObjectUnknown;
	CHECK(GetU32(kAudioObjectSystemObject, kAudioHardwarePropertyDefaultOutputDevice, kGlobal, &device) == noErr && device, "no output device");
	CHECK(ChannelsOf(device, kInput) == 0, "the default output device has an input side, the test does not apply");

	AudioDeviceIOProcID proc = NULL;
	CHECK(AudioDeviceCreateIOProcID(device, ioProc, (void*) &calls, &proc) == noErr, "create");
	CHECK(AudioDeviceStart(device, proc) == noErr, "start");
	for (int i = 0; i < 500 && calls < 5; i++)
		usleep(10000);
	CHECK(AudioDeviceStop(device, proc) == noErr, "stop");
	CHECK(AudioDeviceDestroyIOProcID(device, proc) == noErr, "destroy");

	CHECK(calls >= 5, "%d calls", calls);
	CHECK(nullArguments == 0, "%d of %d calls", nullArguments, calls);
	CHECK(inputBuffers == 0, "%d of %d calls", inputBuffers, calls);
	CHECK(inputTimeSet == 0, "%d of %d calls", inputTimeSet, calls);
	CHECK(clientDataWrong == 0, "%d of %d calls", clientDataWrong, calls);

	printf(failures ? "test_ioproc_arguments: FAILED\n" : "test_ioproc_arguments: OK\n");
	return failures != 0;
}
