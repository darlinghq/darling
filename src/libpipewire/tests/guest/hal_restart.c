// Copyright (C) 2026 Lubos Dolezel
// The CoreAudio HAL survives a restart of the PipeWire server: the devices are reported dead and
// running IO stops, the restarted server's devices appear as new ones, output plays again and
// volume listeners work. Run by hal_restart.sh, which acts on the READY lines.
#include <CoreAudio/CoreAudio.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int failures;
static volatile int devicesChanged, defaultChanged, restarted, alive, stopped, roleVolume, volume;
static volatile unsigned calls;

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

// Reads the volume of the default output all through the restart. session.sh has something in the server's place for a while
// that closes connections unanswered: that must not leave the HAL with a dead connection.
static void* readVolume(void* unused)
{
	while (!restarted)
	{
		AudioObjectPropertyAddress a = { kAudioDevicePropertyVolumeScalar, kAudioDevicePropertyScopeOutput, kAudioObjectPropertyElementMaster };
		Float32 result;
		UInt32 size = sizeof(result);
		AudioObjectGetPropertyData(kAudioObjectSystemObject + 1, &a, 0, NULL, &size, &result);
		usleep(50000);
	}
	return NULL;
}

static OSStatus listen(AudioObjectID object, AudioObjectPropertySelector selector, AudioObjectPropertyScope scope, volatile int* counter)
{
	AudioObjectPropertyAddress a = { selector, scope, kAudioObjectPropertyElementMaster };
	return AudioObjectAddPropertyListener(object, &a, listener, (void*) counter);
}

static UInt32 value(AudioObjectID object, AudioObjectPropertySelector selector)
{
	AudioObjectPropertyAddress a = { selector, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMaster };
	UInt32 result = 0, size = sizeof(result);
	if (AudioObjectGetPropertyData(object, &a, 0, NULL, &size, &result) != noErr)
		return 0xffffffffu;
	return result;
}

static OSStatus proc(AudioObjectID device, const AudioTimeStamp* now, const AudioBufferList* in,
	const AudioTimeStamp* inTime, AudioBufferList* out, const AudioTimeStamp* outTime, void* data)
{
	calls++;
	return noErr;
}

static int plays(AudioDeviceID device)
{
	AudioDeviceIOProcID id;
	calls = 0;
	if (AudioDeviceCreateIOProcID(device, proc, NULL, &id) != noErr || AudioDeviceStart(device, id) != noErr)
		return 0;
	sleep(1);
	const unsigned seen = calls;
	AudioDeviceStop(device, id);
	AudioDeviceDestroyIOProcID(device, id);
	return seen > 10;
}

static int waitFor(volatile int* counter)
{
	for (int i = 0; i < 200 && !*counter; i++)
		usleep(100000);
	return *counter > 0;
}

int main(void)
{
	listen(kAudioObjectSystemObject, kAudioHardwarePropertyDevices, kAudioObjectPropertyScopeGlobal, &devicesChanged);
	listen(kAudioObjectSystemObject, kAudioHardwarePropertyDefaultOutputDevice, kAudioObjectPropertyScopeGlobal, &defaultChanged);
	listen(kAudioObjectSystemObject, kAudioHardwarePropertyServiceRestarted, kAudioObjectPropertyScopeGlobal, &restarted);
	const AudioDeviceID first = value(kAudioObjectSystemObject, kAudioHardwarePropertyDefaultOutputDevice);
	check(first != kAudioObjectUnknown, "there is a default output");
	listen(first, kAudioDevicePropertyDeviceIsAlive, kAudioObjectPropertyScopeGlobal, &alive);
	listen(first, kAudioDevicePropertyIOStoppedAbnormally, kAudioObjectPropertyScopeGlobal, &stopped);
	listen(first, kAudioDevicePropertyVolumeScalar, kAudioDevicePropertyScopeOutput, &volume);
	// the object that stands for the default output stays
	listen(kAudioObjectSystemObject + 1, kAudioDevicePropertyVolumeScalar, kAudioDevicePropertyScopeOutput, &roleVolume);
	AudioDeviceIOProcID id;
	calls = 0;
	check(AudioDeviceCreateIOProcID(first, proc, NULL, &id) == noErr && AudioDeviceStart(first, id) == noErr, "IO started");
	sleep(1);
	check(calls > 10, "the IOProc is called");

	devicesChanged = defaultChanged = 0;
	pthread_t reader;
	pthread_create(&reader, NULL, readVolume, NULL);
	pthread_detach(reader);
	printf("READY restart\n");
	fflush(stdout);
	check(waitFor(&restarted), "kAudioHardwarePropertyServiceRestarted reported");
	sleep(1);
	check(alive > 0 && value(first, kAudioDevicePropertyDeviceIsAlive) == 0, "the old device is reported dead");
	check(stopped > 0, "kAudioDevicePropertyIOStoppedAbnormally reported");
	check(devicesChanged > 0 && defaultChanged > 0, "devices and default output reported");
	const unsigned before = calls;
	usleep(300000);
	check(calls == before, "the old IOProc is not called any more");
	const AudioDeviceID again = value(kAudioObjectSystemObject, kAudioHardwarePropertyDefaultOutputDevice);
	check(again != kAudioObjectUnknown && again != first, "there is a new default output device");
	check(value(again, kAudioDevicePropertyDeviceIsAlive) == 1, "it is alive");
	check(plays(again), "it plays");
	check(plays(kAudioObjectSystemObject + 1), "the object for the default output plays");

	listen(again, kAudioDevicePropertyVolumeScalar, kAudioDevicePropertyScopeOutput, &volume);
	volume = roleVolume = 0;
	printf("READY volume\n");
	fflush(stdout);
	check(waitFor(&volume), "a volume change is reported for the new device");
	check(waitFor(&roleVolume), "and for the object of the default output");

	printf("%s\n", failures ? "FAILED" : "OK");
	return failures != 0;
}
