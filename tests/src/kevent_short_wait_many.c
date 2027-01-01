/*
 * A wait of less than a millisecond in kevent() works however many descriptors and kqueues the process has: it times out
 * with 0 and delivers an event that is due. The same results on macOS 26.7.3. Prints PASS and exits 0.
 *
 * Copyright (C) 2026 Lubos Dolezel
 */
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/event.h>
#include <time.h>
#include <unistd.h>

#define QUEUES 60

int main(void)
{
	const struct timespec wait = { 0, 300000 };
	int queues[QUEUES], ends[2], failures = 0;

	if (pipe(ends) != 0 || write(ends[1], "x", 1) != 1)
		return 1;
	for (int i = 0; i < QUEUES; i++) {
		struct kevent change, event;

		queues[i] = kqueue();
		if (queues[i] < 0) {
			printf("FAIL: kqueue %d: %s\n", i, strerror(errno));
			return 1;
		}
		errno = 0;
		int n = kevent(queues[i], NULL, 0, &event, 1, &wait);
		if (n != 0) {
			printf("FAIL: queue %d without events: %d, %s\n", i, n, strerror(errno));
			failures++;
		}
		EV_SET(&change, ends[0], EVFILT_READ, EV_ADD, 0, 0, NULL);
		if (kevent(queues[i], &change, 1, NULL, 0, NULL) != 0 || kevent(queues[i], NULL, 0, &event, 1, &wait) != 1 ||
			event.ident != (uintptr_t) ends[0]) {
			printf("FAIL: queue %d with an event: %s\n", i, strerror(errno));
			failures++;
		}
	}
	printf(failures ? "FAIL: %d\n" : "PASS\n", failures);
	return failures != 0;
}
