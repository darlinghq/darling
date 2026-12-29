// Copyright (C) 2026 Lubos Dolezel
//
// How the HAL and Audio Queues follow a sound server whose devices and streams come and go: device IDs
// stay the same, listeners are told, IO that the server ends is reported as stopped, and a stream that
// is moved goes on. test_hal_recovery.sh runs it: the program prints "STEP <name>" and the script then
// does that to its private PulseAudio server.
#include <AudioToolbox/AudioToolbox.h>
#include <unistd.h>
#include "hal_test.h"

static volatile int devicesChanged, defaultChanged, aliveChanged, stoppedAbnormally, runningChanged, queueRunningChanged;
static volatile long ioCycles, inputCycles, queueBuffers;

static OSStatus Listener(AudioObjectID object, UInt32 count, const AudioObjectPropertyAddress* addresses, void* context)
{
	(*(volatile int*) context)++;
	return noErr;
}

static OSStatus Play(AudioDeviceID device, const AudioTimeStamp* now, const AudioBufferList* in, const AudioTimeStamp* inTime,
	AudioBufferList* out, const AudioTimeStamp* outTime, void* context)
{
	for (UInt32 i = 0; i < out->mNumberBuffers; i++)
		memset(out->mBuffers[i].mData, 0, out->mBuffers[i].mDataByteSize);
	ioCycles++;
	return noErr;
}

static OSStatus Record(AudioDeviceID device, const AudioTimeStamp* now, const AudioBufferList* in, const AudioTimeStamp* inTime,
	AudioBufferList* out, const AudioTimeStamp* outTime, void* context)
{
	inputCycles++;
	return noErr;
}

static void QueueCallback(void* context, AudioQueueRef queue, AudioQueueBufferRef buffer)
{
	queueBuffers++;
	AudioQueueEnqueueBuffer(queue, buffer, 0, NULL);
}

static void QueueListener(void* context, AudioQueueRef queue, AudioQueuePropertyID property)
{
	queueRunningChanged++;
}

static void Listen(AudioObjectID object, AudioObjectPropertySelector selector, volatile int* counter)
{
	AudioObjectPropertyAddress a = Addr(selector, kGlobal, 0);
	OSStatus status = AudioObjectAddPropertyListener(object, &a, Listener, (void*) counter);
	CHECK(status == noErr, "%d", (int) status);
}

static AudioQueueRef NewQueue(void)
{
	AudioStreamBasicDescription format = { 44100, kAudioFormatLinearPCM, kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked, 8, 1, 8, 2, 32, 0 };
	AudioQueueRef queue;
	OSStatus status = AudioQueueNewOutput(&format, QueueCallback, NULL, NULL, NULL, 0, &queue);
	CHECK(status == noErr, "%d", (int) status);
	for (int i = 0; i < 3; i++)
	{
		AudioQueueBufferRef buffer;
		AudioQueueAllocateBuffer(queue, 4096 * 8, &buffer);
		memset(buffer->mAudioData, 0, 4096 * 8);
		buffer->mAudioDataByteSize = 4096 * 8;
		AudioQueueEnqueueBuffer(queue, buffer, 0, NULL);
	}
	AudioQueueAddPropertyListener(queue, kAudioQueueProperty_IsRunning, QueueListener, NULL);
	return queue;
}

static void Step(const char* name)
{
	printf("STEP %s\n", name);
	fflush(stdout);
}

// Waits up to 20 seconds for the condition.
#define AWAIT(cond) do { for (int i_ = 0; i_ < 200 && !(cond); i_++) usleep(100000); CHECK(cond, "timed out"); } while (0)

// The counter goes on growing.
static int Grows(volatile long* counter)
{
	const long before = *counter;
	for (int i = 0; i < 50 && *counter < before + 3; i++)
		usleep(100000);
	return *counter >= before + 3;
}

static int Listed(AudioDeviceID device)
{
	AudioObjectPropertyAddress a = Addr(kAudioHardwarePropertyDevices, kGlobal, 0);
	AudioDeviceID devices[64];
	UInt32 size = sizeof(devices);
	if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &a, 0, NULL, &size, devices))
		return 0;
	for (UInt32 i = 0; i < size / sizeof(*devices); i++)
		if (devices[i] == device)
			return 1;
	return 0;
}

static UInt32 Running(AudioDeviceID device)
{
	UInt32 value = 99;
	GetU32(device, kAudioDevicePropertyDeviceIsRunning, kGlobal, &value);
	return value;
}

static AudioDeviceID DefaultOutput(void)
{
	AudioObjectPropertyAddress a = Addr(kAudioHardwarePropertyDefaultOutputDevice, kGlobal, 0);
	AudioDeviceID device = kAudioObjectUnknown;
	UInt32 size = sizeof(device);
	AudioObjectGetPropertyData(kAudioObjectSystemObject, &a, 0, NULL, &size, &device);
	return device;
}

static UInt32 QueueRunning(AudioQueueRef queue)
{
	UInt32 value = 99, size = sizeof(value);
	AudioQueueGetProperty(queue, kAudioQueueProperty_IsRunning, &value, &size);
	return value;
}

int main(void)
{
	setvbuf(stdout, NULL, _IOLBF, 0);

	Listen(kAudioObjectSystemObject, kAudioHardwarePropertyDevices, &devicesChanged);
	Listen(kAudioObjectSystemObject, kAudioHardwarePropertyDefaultOutputDevice, &defaultChanged);

	const AudioDeviceID a = DeviceWithUID("darling-rec-a");
	const AudioDeviceID b = DeviceWithUID("darling-rec-b");
	const AudioDeviceID mic = DeviceWithUID("darling-rec-mic");
	CHECK(a != kAudioObjectUnknown && b != kAudioObjectUnknown && mic != kAudioObjectUnknown, "%u %u %u", (unsigned) a, (unsigned) b, (unsigned) mic);
	CHECK(DefaultOutput() == a, "%u != %u", DefaultOutput(), a);

	AudioDeviceIOProcID playA, playB, record;
	AudioDeviceCreateIOProcID(a, Play, NULL, &playA);
	AudioDeviceCreateIOProcID(b, Play, NULL, &playB);
	AudioDeviceCreateIOProcID(mic, Record, NULL, &record);

	// The default device changes and changes back.
	Step("default-b");
	AWAIT(defaultChanged > 0);
	CHECK(DefaultOutput() == b, "%u != %u", DefaultOutput(), b);
	Step("default-a");
	AWAIT(DefaultOutput() == a);

	// A stream that is moved, or whose device is suspended for a while, goes on.
	Listen(a, kAudioDevicePropertyIOStoppedAbnormally, &stoppedAbnormally);
	Listen(a, kAudioDevicePropertyDeviceIsRunning, &runningChanged);
	OSStatus status = AudioDeviceStart(a, playA);
	CHECK(status == noErr, "%d", (int) status);
	CHECK(Grows(&ioCycles), "%ld", ioCycles);
	Step("move");
	sleep(3);
	CHECK(Grows(&ioCycles), "%ld", ioCycles);
	CHECK(Running(a) == 1, "%u", Running(a));
	Step("suspend");
	sleep(3);
	CHECK(Grows(&ioCycles), "%ld", ioCycles);
	CHECK(stoppedAbnormally == 0, "%d", stoppedAbnormally);

	// The server ends the stream: IO has stopped and can be started again.
	runningChanged = 0;
	Step("kill");
	AWAIT(stoppedAbnormally > 0);
	AWAIT(runningChanged > 0);
	CHECK(Running(a) == 0, "%u", Running(a));
	const long after = ioCycles;
	sleep(1);
	CHECK(ioCycles == after, "%ld cycles after the stream ended", ioCycles - after);
	AudioDeviceStop(a, playA);
	status = AudioDeviceStart(a, playA);
	CHECK(status == noErr, "%d", (int) status);
	CHECK(Grows(&ioCycles), "%ld", ioCycles);
	CHECK(AudioDeviceStop(a, playA) == noErr, "stop");

	// The same for input.
	stoppedAbnormally = 0;
	Listen(mic, kAudioDevicePropertyIOStoppedAbnormally, &stoppedAbnormally);
	status = AudioDeviceStart(mic, record);
	CHECK(status == noErr, "%d", (int) status);
	CHECK(Grows(&inputCycles), "%ld", inputCycles);
	Step("kill-input");
	AWAIT(stoppedAbnormally > 0);
	CHECK(Running(mic) == 0, "%u", Running(mic));
	AudioDeviceStop(mic, record);

	// An Audio Queue on the default output reports that it stopped, and plays again when started.
	AudioQueueRef queue = NewQueue();
	status = AudioQueueStart(queue, NULL);
	CHECK(status == noErr, "%d", (int) status);
	CHECK(Grows(&queueBuffers), "%ld", queueBuffers);
	queueRunningChanged = 0;
	Step("kill");
	AWAIT(queueRunningChanged > 0);
	CHECK(QueueRunning(queue) == 0, "%u", QueueRunning(queue));
	status = AudioQueueStart(queue, NULL);
	CHECK(status == noErr, "%d", (int) status);
	CHECK(Grows(&queueBuffers), "%ld", queueBuffers);
	CHECK(QueueRunning(queue) == 1, "%u", QueueRunning(queue));
	AudioQueueStop(queue, true);

	// A device goes away while it plays, and comes back under the same name.
	Listen(b, kAudioDevicePropertyDeviceIsAlive, &aliveChanged);
	status = AudioDeviceStart(b, playB);
	CHECK(status == noErr, "%d", (int) status);
	CHECK(Grows(&ioCycles), "%ld", ioCycles);
	devicesChanged = 0;
	Step("unplug-b");
	AWAIT(aliveChanged > 0);
	AWAIT(devicesChanged > 0);
	UInt32 alive = 99;
	status = GetU32(b, kAudioDevicePropertyDeviceIsAlive, kGlobal, &alive);
	CHECK(status == noErr && alive == 0, "%d %u", (int) status, alive);
	CHECK(!Listed(b), "%u is listed", b);
	CHECK(Listed(a) && DeviceWithUID("darling-rec-a") == a, "%u changed", a);
	CHECK(DeviceWithUID("darling-rec-b") == kAudioObjectUnknown, "%u", DeviceWithUID("darling-rec-b"));
	AudioDeviceStop(b, playB);
	CHECK(Running(b) == 0, "%u", Running(b));
	status = AudioDeviceStart(b, playB);
	CHECK(status != noErr, "a dead device started");
	devicesChanged = 0;
	Step("plug-b");
	AWAIT(devicesChanged > 0);
	const AudioDeviceID b2 = DeviceWithUID("darling-rec-b");
	CHECK(b2 != kAudioObjectUnknown && Listed(b2), "%u", b2);

	// An Audio Queue on the default output goes on when its device goes away: the server moves the stream to
	// another device, or ends it, and then the queue reports that it stopped and plays on the new default.
	Step("default-b");
	AWAIT(DefaultOutput() == b2);
	queue = NewQueue();
	status = AudioQueueStart(queue, NULL);
	CHECK(status == noErr, "%d", (int) status);
	CHECK(Grows(&queueBuffers), "%ld", queueBuffers);
	Step("unplug-b");
	AWAIT(DefaultOutput() == a);
	sleep(2);
	if (!QueueRunning(queue))
	{
		status = AudioQueueStart(queue, NULL);
		CHECK(status == noErr, "%d", (int) status);
	}
	CHECK(Grows(&queueBuffers), "%ld", queueBuffers);
	AudioQueueDispose(queue, true);

	// A server that does not answer makes the start fail rather than pretend to play.
	Step("freeze");
	sleep(4);
	status = AudioDeviceStart(a, playA);
	CHECK(status != noErr, "started on a frozen server");
	CHECK(Running(a) == 0, "%u", Running(a));
	Step("thaw");
	sleep(2);

	// The server restarts: the devices keep their IDs, IO stops and can be started again.
	stoppedAbnormally = 0;
	status = AudioDeviceStart(a, playA);
	CHECK(status == noErr, "%d", (int) status);
	CHECK(Grows(&ioCycles), "%ld", ioCycles);
	Step("restart");
	AWAIT(stoppedAbnormally > 0);
	CHECK(Listed(a), "%u is gone", a);
	sleep(15);
	CHECK(Listed(a) && DeviceWithUID("darling-rec-a") == a, "%u became %u", a, DeviceWithUID("darling-rec-a"));
	CHECK(Listed(mic) && DeviceWithUID("darling-rec-mic") == mic, "%u became %u", mic, DeviceWithUID("darling-rec-mic"));
	CHECK(DefaultOutput() == a, "%u != %u", DefaultOutput(), a);
	AudioDeviceStop(a, playA);
	status = AudioDeviceStart(a, playA);
	CHECK(status == noErr, "%d", (int) status);
	CHECK(Grows(&ioCycles), "%ld", ioCycles);
	AudioDeviceStop(a, playA);

	printf("test_hal_recovery: %s\n", failures ? "FAILED" : "OK");
	return failures ? 1 : 0;
}
