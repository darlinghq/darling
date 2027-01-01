/* SPDX-License-Identifier: GPL-3.0-only */
/* The time of day and time zone of an emulated guest, without host calls that write TSD slot 8 of a guest thread. */
#ifndef MACMLDR_GUEST_ZONE_H
#define MACMLDR_GUEST_ZONE_H

#include <pthread.h>
#include <stddef.h>
#include <sys/time.h>

/* QUIRK: gettimeofday with a time zone pointer stores a value in TSD slot 8 of an arm64 thread that had 0 there; with a
 * null pointer it does not. Evidence: black-box reading of the slot on macOS 26 (tier 2); other versions not checked.
 * That slot must stay 0 on guest threads. Test: guest_commpage_test (slot 8 rows). */
static inline int guest_tod(struct timeval *tv)
{
	return gettimeofday(tv, NULL);
}

static inline void *guest_zone_thread(void *tz)
{
	struct timeval tv;
	return gettimeofday(&tv, (struct timezone *)tz) ? tz : NULL;
}

/* The host's zone, read once on a thread of its own, before the guest runs. Nonzero on failure. */
static inline int guest_zone_read(struct timezone *tz)
{
	pthread_t t;
	void *failed = NULL;
	return pthread_create(&t, NULL, guest_zone_thread, tz) || pthread_join(t, &failed) || failed;
}

#endif
