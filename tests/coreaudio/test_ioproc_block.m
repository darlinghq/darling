// Copyright (C) 2026 Darling contributors
//
// AudioDeviceCreateIOProcIDWithBlock: its errors, that the block and the queue are kept until the ID is destroyed, and
// where the block runs, and that the queue may stop the device and call the HAL while an IO cycle waits for it. Plays a moment of silence on the default output device; with an argument it starts no device.
#include "hal_test.h"
#import <Foundation/Foundation.h>
#include <Block.h>
#include <unistd.h>

static volatile int freed;
static AudioDeviceID device;
static volatile BOOL deallocCallsDevice;
@interface Probe : NSObject
@end
@implementation Probe
- (void) dealloc
{
	// Takes the device's lock, which must not be held while the block is released.
	if (deallocCallsDevice)
		AudioDeviceDestroyIOProcID(device, (AudioDeviceIOProcID) 0x7ffffff0);
	freed++;
	[super dealloc];
}
@end

static volatile int calls, onQueue, nullArguments, afterStop;
static volatile BOOL stopped;
static char queueKey;

// Registers a block that keeps a Probe alive.
static OSStatus create(AudioDeviceIOProcID* proc, dispatch_queue_t queue)
{
	NSAutoreleasePool* pool = [NSAutoreleasePool new];
	Probe* probe = [Probe new];
	OSStatus status = AudioDeviceCreateIOProcIDWithBlock(proc, device, queue, ^(const AudioTimeStamp* now, const AudioBufferList* input,
			const AudioTimeStamp* inputTime, AudioBufferList* output, const AudioTimeStamp* outputTime) {
		if (!probe || !now || !input || !inputTime || !output || !outputTime)
			nullArguments++;
		if (dispatch_get_specific(&queueKey))
			onQueue++;
		if (stopped)
			afterStop++;
		for (UInt32 i = 0; i < output->mNumberBuffers; i++)
			memset(output->mBuffers[i].mData, 0, output->mBuffers[i].mDataByteSize);
		calls++;
	});
	[probe release];
	[pool drain];
	return status;
}

static BOOL reaches(volatile int* counter, int value)
{
	for (int i = 0; i < 500 && *counter < value; i++)
		usleep(10000);
	return *counter >= value;
}

// Runs the block on the queue and waits for it; if it hangs there is no way back.
static void onQueueInTime(dispatch_queue_t queue, const char* what, dispatch_block_t block)
{
	dispatch_semaphore_t done = dispatch_semaphore_create(0);
	dispatch_async(queue, ^{ block(); dispatch_semaphore_signal(done); });
	if (dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) != 0)
	{
		printf("FAIL: %s hangs\ntest_ioproc_block: FAILED\n", what);
		exit(1);
	}
	dispatch_release(done);
}

static void testCallsFromQueue(dispatch_queue_t queue)
{
	printf("the queue calls the HAL\n");
	for (int i = 0; i < 20; i++)
	{
		__block AudioDeviceIOProcID proc = NULL;
		freed = calls = afterStop = 0;
		stopped = NO;
		CHECK(create(&proc, queue) == noErr, "create");
		onQueueInTime(queue, "AudioDeviceStart", ^{ CHECK(AudioDeviceStart(device, proc) == noErr, "start"); });
		CHECK(reaches(&calls, 3), "%d calls", calls);
		onQueueInTime(queue, "AudioDeviceStop", ^{
			Float32 volume;
			usleep(30000); // now an IO cycle waits for the queue
			GetF32(device, kAudioDevicePropertyVolumeScalar, kOutput, 0, &volume);
			CHECK(AudioDeviceStop(device, proc) == noErr, "stop");
			CHECK(AudioDeviceDestroyIOProcID(device, proc) == noErr, "destroy");
			stopped = YES;
		});
		CHECK(reaches(&freed, 1), "the block was not released");
		CHECK(afterStop == 0, "%d calls after AudioDeviceStop", afterStop);
	}

	// The block stops its own IOProc. Its buffers stay valid until it returns.
	static AudioDeviceIOProcID own;
	dispatch_semaphore_t done = dispatch_semaphore_create(0);
	CHECK(AudioDeviceCreateIOProcIDWithBlock(&own, device, queue, ^(const AudioTimeStamp* now, const AudioBufferList* input,
			const AudioTimeStamp* inputTime, AudioBufferList* output, const AudioTimeStamp* outputTime) {
		CHECK(AudioDeviceStop(device, own) == noErr, "stop");
		CHECK(AudioDeviceDestroyIOProcID(device, own) == noErr, "destroy");
		usleep(100000);
		memset(output->mBuffers[0].mData, 0, output->mBuffers[0].mDataByteSize);
		CHECK(now->mHostTime && input->mNumberBuffers == 0 && inputTime->mFlags == 0 && outputTime->mHostTime, "arguments");
		dispatch_semaphore_signal(done);
	}) == noErr, "create");
	CHECK(AudioDeviceStart(device, own) == noErr, "start");
	if (dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) != 0)
	{
		printf("FAIL: AudioDeviceStop in the block hangs\ntest_ioproc_block: FAILED\n");
		exit(1);
	}
	dispatch_release(done);
}

int main(int argc, char** argv)
{
	AudioDeviceIOBlock empty = ^(const AudioTimeStamp* now, const AudioBufferList* input, const AudioTimeStamp* inputTime,
			AudioBufferList* output, const AudioTimeStamp* outputTime) {};
	CHECK(GetU32(kAudioObjectSystemObject, kAudioHardwarePropertyDefaultOutputDevice, kGlobal, &device) == noErr && device, "no output device");

	AudioDeviceIOProcID proc = (AudioDeviceIOProcID) 77;
	CHECK(AudioDeviceCreateIOProcIDWithBlock(&proc, device, NULL, NULL) == kAudioHardwareIllegalOperationError && !proc, "NULL block");
	proc = (AudioDeviceIOProcID) 77;
	CHECK(AudioDeviceCreateIOProcIDWithBlock(&proc, 0x7ffffff0, NULL, empty) == kAudioHardwareBadDeviceError && !proc, "no such device");
	proc = (AudioDeviceIOProcID) 77;
	CHECK(AudioDeviceCreateIOProcIDWithBlock(&proc, kAudioObjectSystemObject, NULL, empty) == kAudioHardwareBadDeviceError && !proc, "system object");
	CHECK(AudioDeviceCreateIOProcIDWithBlock(NULL, device, NULL, empty) == kAudioHardwareIllegalOperationError, "NULL result");

	dispatch_queue_t queue = dispatch_queue_create("ioproc", NULL);
	dispatch_queue_set_specific(queue, &queueKey, &queueKey, NULL);
	for (int withQueue = 0; withQueue < 2; withQueue++)
	{
		printf("%s\n", withQueue ? "on a queue" : "called directly");
		freed = calls = onQueue = nullArguments = afterStop = 0;
		stopped = NO;
		CHECK(create(&proc, withQueue ? queue : NULL) == noErr && proc, "create");
		CHECK(freed == 0, "the block was not copied");
		if (argc < 2)
		{
			CHECK(AudioDeviceStart(device, proc) == noErr, "start");
			CHECK(reaches(&calls, 5), "%d calls", calls);
			CHECK(AudioDeviceStop(device, proc) == noErr, "stop");
			stopped = YES;
			usleep(200000);
			CHECK(afterStop == 0, "%d calls after AudioDeviceStop", afterStop);
			CHECK(onQueue == (withQueue ? calls : 0), "%d of %d calls on the queue", onQueue, calls);
			CHECK(nullArguments == 0, "%d of %d calls", nullArguments, calls);
			CHECK(freed == 0, "the block was released before its ID was destroyed");
		}
		CHECK(AudioDeviceDestroyIOProcID(device, proc) == noErr, "destroy");
		CHECK(reaches(&freed, 1), "the block was not released");
	}
	if (argc < 2)
		testCallsFromQueue(queue);
	dispatch_release(queue);

	// Releasing the block runs a dealloc that calls the device; if that hangs there is no way back.
	printf("a captured object calls the device when the block is released\n");
	freed = 0;
	deallocCallsDevice = YES;
	CHECK(create(&proc, NULL) == noErr, "create");
	dispatch_queue_t other = dispatch_queue_create("destroy", NULL);
	onQueueInTime(other, "AudioDeviceDestroyIOProcID", ^{ CHECK(AudioDeviceDestroyIOProcID(device, proc) == noErr, "destroy"); });
	CHECK(reaches(&freed, 1), "the block was not released");
	dispatch_release(other);

	printf(failures ? "test_ioproc_block: FAILED\n" : "test_ioproc_block: OK\n");
	return failures != 0;
}
