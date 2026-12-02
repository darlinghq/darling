// Copyright (C) 2026 Nikita Shulga
//
// An arm64e program (arm64e-callbacks-main) handing its own functions to
// Darling's plain arm64 libSystem, which calls them with a plain BLR: a qsort()
// comparator and a pthread_create() start routine.

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static int cmp(const void* a, const void* b)
{
	return *(const int*) a - *(const int*) b;
}

static void* thread_main(void* arg)
{
	return (char*) arg + 1;
}

int main(void)
{
	int v[] = { 3, 1, 2 };
	qsort(v, 3, sizeof(v[0]), cmp);
	CHECK(v[0] == 1 && v[1] == 2 && v[2] == 3);

	char buf[2];
	pthread_t thread;
	void* ret = NULL;
	CHECK(pthread_create(&thread, NULL, thread_main, buf) == 0);
	CHECK(pthread_join(thread, &ret) == 0);
	CHECK(ret == buf + 1);

	if (g_failures == 0)
		printf("PASS\n");
	return g_failures ? 1 : 0;
}
