// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Lubos Dolezel
//
// Host test of the memory_written entry of mldr's elf_calls (elfcalls/write_watch.c): no write may go unreported, by the
// process itself, by the kernel, or into new memory at a watched address. Skipped (77) where the kernel cannot watch.

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

#include "elfcalls/write_watch.h"

int __mldr_hide_fd(int fd)
{
	int moved = fcntl(fd, F_DUPFD_CLOEXEC, 200);
	close(fd);
	return moved;
}

#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

int main(void)
{
	const size_t page = (size_t) sysconf(_SC_PAGESIZE), length = 64 * page;
	char* memory = mmap(NULL, length, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	CHECK(memory != MAP_FAILED);
	memory[0] = 1;

	int first = __mldr_memory_written(memory, length);
	if (first < 0)
	{
		printf("SKIP: the kernel cannot watch for writes\n");
		return 77;
	}
	CHECK(first == 1);
	CHECK(__mldr_memory_written(memory, length) == 0);
	CHECK(memory[0] == 1); // a read is not a write
	CHECK(__mldr_memory_written(memory, length) == 0);

	// every page, the ones never touched before too, and more separate runs of pages than one scan returns
	for (size_t i = 0; i < 64; i += 2)
	{
		memory[i * page + 5] = 2;
		CHECK(__mldr_memory_written(memory, length) == 1);
		CHECK(__mldr_memory_written(memory, length) == 0);
	}
	for (size_t i = 0; i < 64; i += 2)
		memory[i * page] = 3;
	CHECK(__mldr_memory_written(memory, length) == 1);
	CHECK(__mldr_memory_written(memory, length) == 0);

	// the same value again is a write
	memory[0] = 3;
	CHECK(__mldr_memory_written(memory, length) == 1);

	// a write the kernel makes
	int zero = open("/dev/zero", O_RDONLY);
	CHECK(zero >= 0 && read(zero, memory + 7 * page, 100) == 100);
	CHECK(__mldr_memory_written(memory, length) == 1);
	CHECK(__mldr_memory_written(memory, length) == 0);

	// new memory at the same address
	CHECK(mmap(memory, length, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0) == memory);
	CHECK(__mldr_memory_written(memory, length) == 1);
	CHECK(__mldr_memory_written(memory, length) == 0);
	memory[page] = 4;
	CHECK(__mldr_memory_written(memory, length) == 1);

	// a fork's child watches its own memory, and takes nothing from the parent's record
	CHECK(__mldr_memory_written(memory, length) == 0);
	memory[2 * page] = 5;
	pid_t child = fork();
	CHECK(child >= 0);
	if (child == 0)
	{
		CHECK(__mldr_memory_written(memory, length) == 1);
		CHECK(__mldr_memory_written(memory, length) == 0);
		memory[3 * page] = 6;
		CHECK(__mldr_memory_written(memory, length) == 1);
		_exit(0);
	}
	int status = 0;
	CHECK(waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0);
	CHECK(__mldr_memory_written(memory, length) == 1);
	CHECK(__mldr_memory_written(memory, length) == 0);

	// two ranges that share a page (buffers next to each other): a look at one does not take the other's write away
	char* left = memory + 8 * page;
	const size_t half = 2 * page + page / 2;
	char* right = left + half;
	__mldr_memory_written(left, half);
	__mldr_memory_written(right, half);
	CHECK(__mldr_memory_written(left, half) == 0);
	CHECK(__mldr_memory_written(right, half) == 0);
	right[0] = 7; // in the page the two share
	CHECK(__mldr_memory_written(left, half) == 1);
	CHECK(__mldr_memory_written(right, half) == 1);
	CHECK(__mldr_memory_written(left, half) == 0);
	CHECK(__mldr_memory_written(right, half) == 0);
	right[half - 1] = 8; // only in the right one's pages
	CHECK(__mldr_memory_written(left, half) == 0);
	CHECK(__mldr_memory_written(right, half) == 1);
	CHECK(__mldr_memory_written(right, half) == 0);

	printf("PASS\n");
	return 0;
}
