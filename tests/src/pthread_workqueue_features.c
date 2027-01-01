/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

/*
 * The work queue features libpthread reports from the kernel, the same for every architecture: maintenance QoS,
 * kevent and workloop support (the bits of libpthread's workqueue_private.h). Apple's libdispatch, which is open
 * source, aborts at start-up without them. Work queues and a dispatch source, which is served by a kevent work queue
 * thread, then work.
 *
 * Prints PASS and exits 0.
 */
#include <dispatch/dispatch.h>
#include <stdio.h>
#include <unistd.h>

int _pthread_workqueue_supported(void);

enum { FEATURE_MAINTENANCE = 0x10, FEATURE_KEVENT = 0x40, FEATURE_WORKLOOP = 0x80 };

static int failures;

static void check(const char *what, int ok)
{
	if (!ok) {
		printf("FAIL: %s\n", what);
		failures++;
	}
}

int main(void)
{
	const int features = _pthread_workqueue_supported();
	check("maintenance QoS", features & FEATURE_MAINTENANCE);
	check("kevent work queues", features & FEATURE_KEVENT);
	check("workloops", features & FEATURE_WORKLOOP);

	dispatch_semaphore_t done = dispatch_semaphore_create(0);
	dispatch_queue_t global = dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0);
	const dispatch_time_t limit = dispatch_time(DISPATCH_TIME_NOW, 20 * NSEC_PER_SEC);

	dispatch_async(global, ^{ dispatch_semaphore_signal(done); });
	check("a block runs", dispatch_semaphore_wait(done, limit) == 0);

	int ends[2];
	check("pipe", pipe(ends) == 0);
	const int input = ends[0];
	dispatch_queue_t queue = dispatch_queue_create("features", NULL);
	dispatch_source_t source = dispatch_source_create(DISPATCH_SOURCE_TYPE_READ, input, 0, queue);
	dispatch_source_set_event_handler(source, ^{
		char byte;
		if (read(input, &byte, 1) == 1)
			dispatch_semaphore_signal(done);
	});
	dispatch_resume(source);
	for (int i = 0; i < 100; i++) {
		check("write", write(ends[1], "x", 1) == 1);
		if (dispatch_semaphore_wait(done, limit) != 0) {
			check("a read source fires", 0);
			break;
		}
	}

	if (failures)
		return 1;
	printf("PASS\n");
	return 0;
}
