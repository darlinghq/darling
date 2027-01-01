// Copyright (C) 2026 Lubos Dolezel
//
// Anonymous shared memory: what a process and its forked child write there is seen by the other one, unlike private
// memory, and the offset argument does not matter.
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

#define LENGTH (3 * 65536)

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s (%s)\n", __LINE__, #cond, strerror(errno)); g_failures++; } } while (0)

int main(void)
{
	volatile char* shared = mmap(NULL, LENGTH, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANON, -1, 0);
	volatile char* own = mmap(NULL, LENGTH, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
	int toChild[2], status = -1;
	char byte = 0;
	pid_t child;

	CHECK(shared != MAP_FAILED);
	CHECK(own != MAP_FAILED);
	if (g_failures)
		return 1;
	CHECK(shared[0] == 0 && shared[LENGTH - 1] == 0);
	shared[0] = 1;
	own[0] = 1;
	CHECK(pipe(toChild) == 0);

	child = fork();
	CHECK(child >= 0);
	if (child == 0)
	{
		if (shared[0] != 1)
			_exit(1);
		shared[LENGTH - 1] = 2;
		own[0] = 3;
		// written by the parent after the fork
		if (read(toChild[0], &byte, 1) != 1 || shared[65536] != 4)
			_exit(2);
		_exit(0);
	}
	shared[65536] = 4;
	CHECK(write(toChild[1], &byte, 1) == 1);
	CHECK(waitpid(child, &status, 0) == child);
	CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);
	CHECK(shared[LENGTH - 1] == 2);
	CHECK(own[0] == 1);

	CHECK(munmap((void*) shared, LENGTH) == 0);
	shared = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANON, -1, 4096 * 16);
	CHECK(shared != MAP_FAILED);
	if (shared != MAP_FAILED)
		CHECK(shared[0] == 0);

	printf(g_failures ? "FAILED: %d\n" : "PASS mmap_shared_anon\n", g_failures);
	return g_failures != 0;
}
