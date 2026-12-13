// Copyright (C) 2026 Lubos Dolezel
//
// Threads that ask the PulseAudio backend of CoreAudio for the default output device at the same time, while the backend fails to connect to
// a sound server (there is none). The attempt of one thread has a main loop of its own, which the other threads must not see until the
// connection has worked: they would run it (syncPA runs a block on the loop, from any thread) while PulseAudio's client library is
// still being set up on it by the thread that made it, and a call then never came back. The calls only have to come back and the process
// must stay alive. The test points PipeWire and PulseAudio at sockets that do not exist, so it needs no special setup of the guest.
#include <CoreAudio/CoreAudio.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <mach-o/dyld.h>

enum { kThreads = 2, kRounds = 4 };

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void* worker(void* arg)
{
	for (int i = 0; i < kRounds; i++)
	{
		AudioObjectPropertyAddress address = { kAudioHardwarePropertyDefaultOutputDevice, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMaster };
		AudioDeviceID device = 0xDEADBEEF;
		UInt32 size = sizeof(device);

		// with no sound server there is no device, as on a Mac without any
		CHECK(AudioObjectGetPropertyData(kAudioObjectSystemObject, &address, 0, NULL, &size, &device) == noErr && device == kAudioObjectUnknown);
	}
	return NULL;
}

int main(void)
{
	pthread_t threads[kThreads];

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
	for (long i = 0; i < kThreads; i++)
		CHECK(pthread_create(&threads[i], NULL, worker, (void*) i) == 0);
	for (long i = 0; i < kThreads; i++)
		pthread_join(threads[i], NULL);
	printf(g_failures ? "FAILED\n" : "PASS\n");
	return g_failures != 0;
}
