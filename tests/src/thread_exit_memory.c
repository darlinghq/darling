/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * A thread that was joined must leave no memory mapped behind: programs start
 * and end threads for as long as they run.
 */
#include <mach/mach.h>
#include <pthread.h>
#include <stdio.h>

#define THREADS 2000
/* room for caches that fill up late; 8 KiB per thread would already exceed it */
#define ALLOWED_MB 16

static void* nothing(void* arg)
{
	return arg;
}

static unsigned long virtual_megabytes(void)
{
	mach_task_basic_info_data_t info;
	mach_msg_type_number_t count = MACH_TASK_BASIC_INFO_COUNT;

	if (task_info(mach_task_self(), MACH_TASK_BASIC_INFO, (task_info_t) &info, &count) != KERN_SUCCESS)
		return 0;
	return info.virtual_size >> 20;
}

static int run(int threads)
{
	for (int i = 0; i < threads; i++)
	{
		pthread_t thread;

		if (pthread_create(&thread, NULL, nothing, NULL) != 0 || pthread_join(thread, NULL) != 0)
			return 0;
	}
	return 1;
}

int main(void)
{
	unsigned long before, after;

	if (!run(200))
		return 1;
	before = virtual_megabytes();
	if (before == 0 || !run(THREADS))
		return 1;
	after = virtual_megabytes();

	printf("virtual size %lu MB, %lu MB after %d threads\n", before, after, THREADS);
	if (after > before + ALLOWED_MB)
	{
		printf("FAIL: joined threads leave memory behind\n");
		return 1;
	}
	printf("PASS\n");
	return 0;
}
