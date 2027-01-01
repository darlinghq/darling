// Copyright (C) 2026 Lubos Dolezel
// A thread starts playing and listens for the volume, and ends. The IOProc is still called, and a change of the volume is still
// reported. Run by hal_restart.sh, which changes the volume at the READY line. With the argument
// "playback" only the first part is run: the PulseAudio backend (PIPEWIRE_REMOTE=none in the environment) does not follow the
// server's volume.
#include <CoreAudio/CoreAudio.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int failures;
static volatile int volumeChanged;
static volatile unsigned calls;
static AudioDeviceIOProcID procID;

static void check(int ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failures++;
	fflush(stdout);
}

static OSStatus silence(AudioObjectID device, const AudioTimeStamp* now, const AudioBufferList* input, const AudioTimeStamp* inputTime,
	AudioBufferList* output, const AudioTimeStamp* outputTime, void* data)
{
	for (UInt32 i = 0; i < output->mNumberBuffers; i++)
		memset(output->mBuffers[i].mData, 0, output->mBuffers[i].mDataByteSize);
	calls++;
	return noErr;
}

static OSStatus listener(AudioObjectID object, UInt32 count, const AudioObjectPropertyAddress* addresses, void* data)
{
	volumeChanged = 1;
	return noErr;
}

static void* begin(void* unused)
{
	const AudioObjectID device = kAudioObjectSystemObject + 1;
	AudioObjectPropertyAddress a = { kAudioDevicePropertyVolumeScalar, kAudioDevicePropertyScopeOutput, kAudioObjectPropertyElementMaster };
	OSStatus status = AudioObjectAddPropertyListener(device, &a, listener, NULL);
	if (status == noErr)
		status = AudioDeviceCreateIOProcID(device, silence, NULL, &procID);
	if (status == noErr)
		status = AudioDeviceStart(device, procID);
	check(status == noErr, "a thread starts playing and listens for the volume");
	return NULL;
}

int main(int argc, char** argv)
{
	pthread_t thread;
	pthread_create(&thread, NULL, begin, NULL);
	pthread_join(thread, NULL);
	sleep(2);
	const unsigned before = calls;
	sleep(1);
	check(calls > before + 10, "the IOProc is called after the thread has ended");
	if (argc < 2 || strcmp(argv[1], "playback") != 0)
	{
		printf("READY volume\n");
		fflush(stdout);
		for (int i = 0; i < 100 && !volumeChanged; i++)
			usleep(100000);
		check(volumeChanged, "a change of the volume is reported");
	}
	check(AudioDeviceStop(kAudioObjectSystemObject + 1, procID) == noErr, "AudioDeviceStop");
	printf("%s\n", failures ? "FAILED" : "PASSED");
	return failures != 0;
}
