// Copyright (C) 2026 Lubos Dolezel
//
// A system with no sound server has no audio device, as a Mac without any: the default output and input device
// properties of the system object answer kAudioObjectUnknown with no error, an audio output queue is created but
// can be neither primed nor started (kAudioQueueErr_InvalidDevice, as on macOS 26.7.3), and where macOS has the Sound Manager
// (32-bit) SndNewChannel fails with -2004 and leaves the channel pointer alone (see sound_manager_channels.c for
// the observation on macOS 10.14.4). The test points PipeWire and PulseAudio at sockets that do not exist, so it needs
// no special setup of the guest.
#include <CoreAudio/CoreAudio.h>
#include <AudioToolbox/AudioToolbox.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <mach-o/dyld.h>
#if !__LP64__
#include <Carbon/Carbon.h>
#endif

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static OSStatus defaultDevice(AudioObjectPropertySelector selector, AudioDeviceID* device)
{
	AudioObjectPropertyAddress address = { selector, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMaster };
	UInt32 size = sizeof(*device);

	*device = 0xDEADBEEF;
	return AudioObjectGetPropertyData(kAudioObjectSystemObject, &address, 0, NULL, &size, device);
}

static void queueCallback(void* userData, AudioQueueRef queue, AudioQueueBufferRef buffer)
{
}

static void testQueue(void)
{
	AudioStreamBasicDescription format = { 44100, kAudioFormatLinearPCM,
		kLinearPCMFormatFlagIsSignedInteger | kLinearPCMFormatFlagIsPacked, 4, 1, 4, 2, 16, 0 };
	AudioQueueRef queue = NULL;
	AudioQueueBufferRef buffer = NULL;
	UInt32 frames = 0;

	CHECK(AudioQueueNewOutput(&format, queueCallback, NULL, NULL, NULL, 0, &queue) == noErr);
	if (!queue)
		return;
	CHECK(AudioQueueAllocateBuffer(queue, 4096, &buffer) == noErr);
	if (buffer)
	{
		memset(buffer->mAudioData, 0, 4096);
		buffer->mAudioDataByteSize = 4096;
		CHECK(AudioQueueEnqueueBuffer(queue, buffer, 0, NULL) == noErr);
	}
	CHECK(AudioQueuePrime(queue, 0, &frames) == kAudioQueueErr_InvalidDevice);
	CHECK(AudioQueueStart(queue, NULL) == kAudioQueueErr_InvalidDevice);
	AudioQueueDispose(queue, true);
}

int main(void)
{
	AudioDeviceID device;

	// No PipeWire and no PulseAudio server can be found, whatever the guest has running. The sound libraries read
	// the environment of the process as it was started, so the test starts itself again with it changed.
	if (!getenv("DARLING_TEST_NO_SOUND_SERVER"))
	{
		char path[4096];
		uint32_t size = sizeof(path);

		setenv("DARLING_TEST_NO_SOUND_SERVER", "1", 1);
		setenv("XDG_RUNTIME_DIR", "/nonexistent-darling-test", 1);
		setenv("PIPEWIRE_RUNTIME_DIR", "/nonexistent-darling-test", 1);
		setenv("PIPEWIRE_REMOTE", "/nonexistent-darling-test/pipewire-0", 1);
		setenv("PULSE_RUNTIME_PATH", "/nonexistent-darling-test", 1);
		setenv("PULSE_SERVER", "unix:/nonexistent-darling-test/native", 1);
		if (_NSGetExecutablePath(path, &size) != 0)
		{
			printf("FAIL: no path of the executable\n");
			return 1;
		}
		execv(path, (char* []) { path, NULL });
		printf("FAIL: execv: %s\n", strerror(errno));
		return 1;
	}
	CHECK(defaultDevice(kAudioHardwarePropertyDefaultOutputDevice, &device) == noErr && device == kAudioObjectUnknown);
	CHECK(defaultDevice(kAudioHardwarePropertyDefaultInputDevice, &device) == noErr && device == kAudioObjectUnknown);
	testQueue();
#if !__LP64__
	SndChannelPtr channel = NULL;

	CHECK(SndNewChannel(&channel, sampledSynth, initMono, NULL) == -2004 && channel == NULL);
#endif
	printf(g_failures ? "FAILED\n" : "PASS\n");
	return g_failures != 0;
}
