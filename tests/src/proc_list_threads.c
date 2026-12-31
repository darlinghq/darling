/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * proc_pidinfo(PROC_PIDLISTTHREADS) lists thread handles, and each of them is
 * accepted by PROC_PIDTHREADINFO.
 */
#include <libproc.h>
#include <mach/mach.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <unistd.h>

#define WORKERS 3

static int failures;

#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

static void* worker(void* arg)
{
	char byte;

	read((int)(intptr_t) arg, &byte, 1);
	return NULL;
}

static uint64_t handle_of(pthread_t thread)
{
	thread_identifier_info_data_t info = { 0 };
	mach_msg_type_number_t count = THREAD_IDENTIFIER_INFO_COUNT;

	CHECK(thread_info(pthread_mach_thread_np(thread), THREAD_IDENTIFIER_INFO,
			(thread_info_t) &info, &count) == KERN_SUCCESS);
	return info.thread_handle;
}

int main(void)
{
	pthread_t threads[WORKERS + 1];
	uint64_t listed[64];
	int stop[2];

	CHECK(pipe(stop) == 0);
	threads[0] = pthread_self();
	for (int i = 1; i <= WORKERS; i++)
		CHECK(pthread_create(&threads[i], NULL, worker, (void*)(intptr_t) stop[0]) == 0);
	/* a thread is listed once it runs */
	usleep(100000);

	int bytes = proc_pidinfo(getpid(), PROC_PIDLISTTHREADS, 0, listed, sizeof(listed));
	CHECK(bytes >= (int)((WORKERS + 1) * sizeof(uint64_t)));
	int count = bytes > 0 ? bytes / (int) sizeof(uint64_t) : 0;

	for (int i = 0; i <= WORKERS; i++)
	{
		uint64_t handle = handle_of(threads[i]);
		int found = 0;

		for (int j = 0; j < count; j++)
			found |= listed[j] == handle;
		CHECK(found);
	}
	for (int j = 0; j < count; j++)
	{
		struct proc_threadinfo info;

		CHECK(proc_pidinfo(getpid(), PROC_PIDTHREADINFO, listed[j], &info, sizeof(info)) == (int) sizeof(info));
	}

	/* a smaller buffer is filled as far as it goes */
	listed[1] = 0;
	CHECK(proc_pidinfo(getpid(), PROC_PIDLISTTHREADS, 0, listed, sizeof(uint64_t)) == (int) sizeof(uint64_t));
	CHECK(listed[1] == 0);

	close(stop[1]);
	for (int i = 1; i <= WORKERS; i++)
		pthread_join(threads[i], NULL);

	printf("%s\n", failures ? "FAIL" : "PASS");
	return failures != 0;
}
