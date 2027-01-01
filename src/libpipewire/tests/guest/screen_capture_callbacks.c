// Copyright (C) 2026 Darling contributors
//
// Licensed under the GNU General Public License version 3 or later, the same as the rest of this project.
//
// The callbacks of a screen capture stream run on a thread of macOS code, not on one of PipeWire: that one has the thread
// data of the thread that opened the stream, and a condition variable between the two then returns to the wrong stack.
// Run by screen_capture_callbacks.py. The argument is the number of streams to open one after the other.
#include <screen_capture_backend.h>

#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t arrived = PTHREAD_COND_INITIALIZER;
static pthread_t opener;
static int frames;
static atomic_int first, own_thread;

static void first_frame(const struct darling_screen_capture_frame* frame, void* data)
{
	atomic_store(&own_thread, !pthread_equal(pthread_self(), opener));
	atomic_store(&first, 1);
}

static void next_frame(const struct darling_screen_capture_frame* frame, void* data)
{
	pthread_mutex_lock(&lock);
	frames++;
	pthread_cond_signal(&arrived);
	pthread_mutex_unlock(&lock);
}

static struct darling_screen_capture_stream* begin(void (*frame)(const struct darling_screen_capture_frame*, void*))
{
	struct darling_screen_capture_callbacks callbacks = { .frame = frame };
	struct darling_screen_capture_stream* stream = NULL;
	if (darling_screen_capture_open(0, 0, 0, 0, 0, 0, &callbacks, NULL, &stream) != 0
		|| darling_screen_capture_start(stream, 1) != 0 || darling_screen_capture_wait(stream, 5000) != 0)
	{
		printf("FAIL: a stream does not start\n");
		exit(1);
	}
	return stream;
}

int main(int argc, char** argv)
{
	int streams = argc > 1 ? atoi(argv[1]) : 60, delivered = 0;
	struct darling_screen_capture_stream* stream;

	setvbuf(stdout, NULL, _IONBF, 0);
	opener = pthread_self();
	stream = begin(first_frame);
	for (int i = 0; i < 500 && !atomic_load(&first); i++)
		usleep(10000);
	darling_screen_capture_close(stream);
	printf("%s: a frame arrives\n", atomic_load(&first) ? "PASS" : "FAIL");
	printf("%s: the callback has a thread of its own\n", atomic_load(&own_thread) ? "PASS" : "FAIL");

	for (int i = 0; i < streams; i++)
	{
		struct timespec deadline;
		frames = 0;
		stream = begin(next_frame);
		clock_gettime(CLOCK_REALTIME, &deadline);
		deadline.tv_sec += 3;
		pthread_mutex_lock(&lock);
		while (!frames && pthread_cond_timedwait(&arrived, &lock, &deadline) == 0)
			;
		delivered += frames != 0;
		pthread_mutex_unlock(&lock);
		darling_screen_capture_close(stream);
	}
	printf("%s: %d of %d streams deliver a frame\n", delivered == streams ? "PASS" : "FAIL", delivered, streams);
	return !atomic_load(&own_thread) || delivered != streams;
}
