// Copyright (C) 2026 Darling Developers
//
// AudioQueueReset, Stop, Start, Pause and Flush hammered from one thread while a second thread reads the
// time and sets parameters, and the callback thread returns buffers: the shape of AVFoundation's audio
// thread, which resets the queue on every seek while the callbacks come back through the queue's own
// callback thread.
//
// The documented contract is kept: every call comes from a client thread or a callback, nothing is
// disposed while another call is in flight, and the queue is disposed once at the end. The checks are
// what the header promises:
//   - AudioQueueReset returns only after every buffer that was enqueued has come back through the callback;
//   - no call fails, and nothing aborts. Before the pthread_cond_wait fix in libpthread (see
//     tests/src/psynch_cond_wait_shared.c), the wait in AudioQueueOutput::drainCallbacks failed with
//     EINVAL while the queue's own thread waited on the same condition variable, and the process died in
//     std::terminate with "condition_variable wait failed: Invalid argument".
// With no output device the queue is not started: the buffers still go in and out through Reset.
//
// Usage: audioqueue-reset-stress [iterations=3000 [seed=1 [max-pause-ms=5]]]
//   guest-cc.sh -a x86_64 -o audioqueue-reset-stress tests/audioqueue-reset-stress.c -framework AudioToolbox -framework CoreFoundation
// Exits 0 if everything passed, 1 on failure.
#include <AudioToolbox/AudioToolbox.h>
#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define BUFFERS 8

static int g_failures = 0;
static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_wake = PTHREAD_COND_INITIALIZER;
static int g_busy[BUFFERS];
static atomic_long g_enqueued;
static atomic_long g_returned;
static atomic_bool g_stop_helper;
static AudioQueueRef g_queue;
static AudioQueueBufferRef g_buffers[BUFFERS];
static uint64_t g_rng;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)
#define CHECK_EQ(a, b) do { long _a = (long)(a), _b = (long)(b); if (_a != _b) { printf("FAIL %d: %s == %ld, expected %ld\n", __LINE__, #a, _a, _b); g_failures++; } } while (0)

static void on_alarm(int sig)
{
	(void) sig;
	static const char message[] = "FAIL: timed out\n";
	write(2, message, sizeof(message) - 1);
	_exit(2);
}

static uint64_t next_random(void)
{
	g_rng ^= g_rng << 13;
	g_rng ^= g_rng >> 7;
	g_rng ^= g_rng << 17;
	return g_rng;
}

static void sleep_us(long us)
{
	struct timespec ts = { us / 1000000, (us % 1000000) * 1000 };
	nanosleep(&ts, NULL);
}

// The buffer-done callback of AVPlaybackEngine: marks the buffer free and wakes the audio thread.
static void buffer_done(void* user, AudioQueueRef q, AudioQueueBufferRef b)
{
	(void) user;
	(void) q;
	pthread_mutex_lock(&g_lock);
	g_busy[(long) b->mUserData - 1] = 0;
	pthread_cond_broadcast(&g_wake);
	pthread_mutex_unlock(&g_lock);
	atomic_fetch_add(&g_returned, 1);
}

static void enqueue_free_buffers(void)
{
	for (int i = 0; i < BUFFERS; i++)
	{
		pthread_mutex_lock(&g_lock);
		int free = !g_busy[i];
		if (free)
			g_busy[i] = 1;
		pthread_mutex_unlock(&g_lock);
		if (!free)
			continue;
		g_buffers[i]->mAudioDataByteSize = g_buffers[i]->mAudioDataBytesCapacity;
		atomic_fetch_add(&g_enqueued, 1);
		OSStatus status = AudioQueueEnqueueBuffer(g_queue, g_buffers[i], 0, NULL);
		if (status != noErr)
		{
			printf("FAIL %d: AudioQueueEnqueueBuffer %d\n", __LINE__, (int) status);
			g_failures++;
			atomic_fetch_sub(&g_enqueued, 1);
			pthread_mutex_lock(&g_lock);
			g_busy[i] = 0;
			pthread_mutex_unlock(&g_lock);
		}
	}
}

// Reads the time and sets parameters from a thread of its own, as a client's UI thread does.
static void* helper(void* arg)
{
	(void) arg;
	float volume = 0.5f;
	while (!atomic_load(&g_stop_helper))
	{
		AudioTimeStamp stamp;
		Boolean discontinuity;
		AudioQueueGetCurrentTime(g_queue, NULL, &stamp, &discontinuity);
		volume = volume > 0.9f ? 0.1f : volume + 0.1f;
		AudioQueueSetParameter(g_queue, kAudioQueueParam_Volume, volume);
		sleep_us(200);
	}
	return NULL;
}

int main(int argc, char** argv)
{
	signal(SIGALRM, on_alarm);
	long iterations = argc > 1 ? atol(argv[1]) : 3000;
	g_rng = (argc > 2 ? strtoull(argv[2], NULL, 10) : 1) * 0x9E3779B97F4A7C15ull | 1;
	long max_pause_us = (argc > 3 ? atol(argv[3]) : 5) * 1000;
	alarm(iterations / 20 + 60);

	// The format AVPlaybackEngine plays: interleaved float, 50 ms buffers.
	AudioStreamBasicDescription f = { 48000, kAudioFormatLinearPCM,
		kAudioFormatFlagsNativeFloatPacked, 8, 1, 8, 2, 32, 0 };
	CHECK_EQ(AudioQueueNewOutput(&f, buffer_done, NULL, NULL, NULL, 0, &g_queue), noErr);
	if (!g_queue)
		return 1;
	UInt32 enable = 1;
	CHECK_EQ(AudioQueueSetProperty(g_queue, kAudioQueueProperty_EnableTimePitch, &enable, sizeof(enable)), noErr);
	for (int i = 0; i < BUFFERS; i++)
	{
		CHECK_EQ(AudioQueueAllocateBuffer(g_queue, 2400 * 8, &g_buffers[i]), noErr);
		memset(g_buffers[i]->mAudioData, 0, g_buffers[i]->mAudioDataBytesCapacity);
		g_buffers[i]->mUserData = (void*) (long) (i + 1);
	}

	int started = 0;
	{
		enqueue_free_buffers();
		OSStatus status = AudioQueueStart(g_queue, NULL);
		if (status == noErr)
			started = 1;
		else
			printf("note: AudioQueueStart returned %d: running without an output device\n", (int) status);
		(void) AudioQueueStop(g_queue, true);
		CHECK_EQ(AudioQueueReset(g_queue), noErr);
		CHECK_EQ(atomic_load(&g_returned), atomic_load(&g_enqueued));
	}

	pthread_t thread;
	pthread_create(&thread, NULL, helper, NULL);

	long resets = 0;
	for (long i = 0; i < iterations && g_failures == 0; i++)
	{
		enqueue_free_buffers();
		if (started && next_random() % 8 == 0)
			CHECK_EQ(AudioQueueStart(g_queue, NULL), noErr);
		sleep_us(next_random() % (max_pause_us + 1));
		switch (next_random() % 6)
		{
			case 0:
				CHECK_EQ(AudioQueueFlush(g_queue), noErr);
				break;
			case 1:
				if (started)
					CHECK_EQ(AudioQueuePause(g_queue), noErr);
				break;
			case 2:
				// A seek while the queue is stopped, as AVPlaybackEngine does on an algorithm change.
				CHECK_EQ(AudioQueueStop(g_queue, true), noErr);
				break;
			default:
				break;
		}
		// Every seek: the buffers come back through the callback before Reset returns.
		CHECK_EQ(AudioQueueReset(g_queue), noErr);
		resets++;
		CHECK_EQ(atomic_load(&g_returned), atomic_load(&g_enqueued));
	}

	atomic_store(&g_stop_helper, 1);
	pthread_join(thread, NULL);
	CHECK_EQ(AudioQueueStop(g_queue, true), noErr);
	CHECK_EQ(AudioQueueReset(g_queue), noErr);
	CHECK_EQ(atomic_load(&g_returned), atomic_load(&g_enqueued));
	CHECK_EQ(AudioQueueDispose(g_queue, true), noErr);

	printf("%s: %ld resets, %ld buffers enqueued, %ld returned\n", g_failures ? "FAIL" : "PASS", resets,
		atomic_load(&g_enqueued), atomic_load(&g_returned));
	return g_failures ? 1 : 0;
}
