// Copyright (C) 2026 Darling contributors
//
// Closing a screen capture stream ends the wait of the stream's thread. The streams here are paused, so that no frame
// comes and ends it, and most closes must not take half as long as that wait (100 ms). A stream closed by its own
// callback calls it no more. A guest program for a session with a screen capture portal; not run by ctest. Link it with
// libdarling_pipewire_client.a, libdarling_dbus_loader.a, libpipewire.dylib and libdarling-pwclient.dylib of the build.
#include <screen_capture_backend.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

#define ROUNDS 20

static struct darling_screen_capture_stream *_Atomic stream;
static atomic_int frames, close_in_callback;

static double now(void) {
	struct timespec time;
	clock_gettime(CLOCK_MONOTONIC, &time);
	return time.tv_sec * 1e3 + time.tv_nsec / 1e6;
}

static void frame(const struct darling_screen_capture_frame *frame, void *data) {
	if (atomic_load(&close_in_callback))
		darling_screen_capture_close(atomic_load(&stream));
	atomic_fetch_add(&frames, 1);
}

static void begin(void) {
	struct darling_screen_capture_callbacks callbacks = { .frame = frame };
	struct darling_screen_capture_stream *opened = NULL;
	atomic_store(&frames, 0);
	int error = darling_screen_capture_open(0, 0, 0, 0, 0, 0, &callbacks, NULL, &opened);
	atomic_store(&stream, opened);
	if (error == 0)
		error = darling_screen_capture_start(opened, 1);
	for (int i = 0; i < 500 && error == 0 && !atomic_load(&frames); i++)
		usleep(10000);
	if (!atomic_load(&frames)) {
		printf("FAIL: a stream gives no frame (%d)\n", error);
		exit(1);
	}
}

static int compare(const void *a, const void *b) {
	double x = *(const double *) a, y = *(const double *) b;
	return (x > y) - (x < y);
}

int main(void) {
	double times[ROUNDS];
	int failures = 0;
	setvbuf(stdout, NULL, _IONBF, 0);
	alarm(60);

	for (int i = 0; i < ROUNDS; i++) {
		begin();
		darling_screen_capture_start(atomic_load(&stream), 0);
		usleep(20000); // the pause has ended a wait too: the thread is in the next one
		double start = now();
		darling_screen_capture_close(atomic_load(&stream));
		times[i] = now() - start;
	}
	qsort(times, ROUNDS, sizeof(times[0]), compare);
	int slow = times[ROUNDS / 2] >= 50;
	failures += slow;
	printf("%s: a close takes %.1f ms (median, %.1f to %.1f)\n", slow ? "FAIL" : "PASS", times[ROUNDS / 2], times[0],
		times[ROUNDS - 1]);

	atomic_store(&close_in_callback, 1);
	int more = 0;
	for (int i = 0; i < ROUNDS; i++) {
		begin();
		usleep(100000);
		more += atomic_load(&frames) - 1;
	}
	failures += more != 0;
	printf("%s: %d frames after a close in the callback\n", more ? "FAIL" : "PASS", more);
	return failures != 0;
}
