/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "emu_arm64_vm.h"

#include <errno.h>
#include <linux/futex.h>
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/uio.h>
#include <sys/wait.h>
#include <unistd.h>

#define CHECK(condition) do { \
	if (!(condition)) { \
		fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
		exit(1); \
	} \
} while (0)

struct invalidation {
	uint64_t address;
	size_t size;
	unsigned count;
};

static void invalidate(void* context, uint64_t address, size_t size)
{
	struct invalidation* event = context;
	event->address = address;
	event->size = size;
	++event->count;
}

struct copy_test {
	struct emu_arm64_vm* vm;
	uintptr_t address;
	size_t size;
};

static void* toggle_protection(void* context)
{
	const struct copy_test* test = context;
	for (unsigned i = 0; i < 2000; ++i) {
		CHECK(emu_arm64_vm_protect(test->vm, test->address, test->size, PROT_NONE) == 0);
		CHECK(emu_arm64_vm_protect(test->vm, test->address, test->size, PROT_READ | PROT_WRITE) == 0);
	}
	return NULL;
}

static void test_concurrent_access(size_t page)
{
	struct emu_arm64_vm vm = EMU_ARM64_VM_INITIALIZER;
	const long mapped = emu_arm64_vm_map(&vm, 0, page, PROT_READ | PROT_WRITE,
		MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	CHECK(mapped > 0);
	struct copy_test copy = {&vm, (uintptr_t)mapped, page};
	uint64_t expected = 0x0123456789abcdef;
	const uint64_t replacement = 0xfedcba9876543210;
	CHECK(emu_arm64_vm_write(&vm, copy.address, &expected, sizeof(expected)));
	CHECK(emu_arm64_vm_exchange(&vm, copy.address, &expected, &replacement, sizeof(expected)) ==
		DARLING_EMU_ARM64_EXCHANGED);
	CHECK(emu_arm64_vm_exchange(&vm, copy.address, &expected, &replacement, sizeof(expected)) ==
		DARLING_EMU_ARM64_MISMATCH);
	CHECK(expected == replacement);
	CHECK(emu_arm64_vm_exchange(&vm, copy.address + 1, &expected, &replacement, sizeof(expected)) ==
		DARLING_EMU_ARM64_EXCHANGE_FAULT);

	pthread_t writer;
	CHECK(pthread_create(&writer, NULL, toggle_protection, &copy) == 0);
	for (unsigned i = 0; i < 20000; ++i) {
		uint64_t current = 0;
		if (emu_arm64_vm_read(&vm, copy.address, &current, sizeof(current), false))
			CHECK(current == replacement);
		else
			CHECK(current == 0);
	}
	CHECK(pthread_join(writer, NULL) == 0);
	CHECK(emu_arm64_vm_unmap(&vm, copy.address, page) == 0);
	uint64_t current;
	CHECK(!emu_arm64_vm_read(&vm, copy.address, &current, sizeof(current), false));
	emu_arm64_vm_destroy(&vm);
}

// Compare-exchanges of several threads on one word while another thread changes the protection of the next page:
// each increment is an atomic of its own (the exchange holds the VM lock shared, as a write does), so none is lost.
enum { EXCHANGE_THREADS = 4, EXCHANGE_INCREMENTS = 20000 };

static void* add_by_exchange(void* context)
{
	const struct copy_test* test = context;
	for (unsigned i = 0; i < EXCHANGE_INCREMENTS; ++i) {
		uint64_t expected = 0;
		CHECK(emu_arm64_vm_read(test->vm, test->address, &expected, sizeof(expected), false));
		for (;;) {
			const uint64_t replacement = expected + 1;
			const enum darling_emu_arm64_exchange result =
				emu_arm64_vm_exchange(test->vm, test->address, &expected, &replacement, sizeof(expected));
			if (result == DARLING_EMU_ARM64_EXCHANGED)
				break;
			CHECK(result == DARLING_EMU_ARM64_MISMATCH);
		}
	}
	return NULL;
}

static void test_concurrent_exchanges(size_t page)
{
	struct emu_arm64_vm vm = EMU_ARM64_VM_INITIALIZER;
	const long mapped = emu_arm64_vm_map(&vm, 0, 2 * page, PROT_READ | PROT_WRITE,
		MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	CHECK(mapped > 0);
	struct copy_test counter = {&vm, (uintptr_t)mapped, sizeof(uint64_t)};
	struct copy_test next = {&vm, (uintptr_t)mapped + page, page};
	pthread_t threads[EXCHANGE_THREADS], writer;
	CHECK(pthread_create(&writer, NULL, toggle_protection, &next) == 0);
	for (unsigned i = 0; i < EXCHANGE_THREADS; ++i)
		CHECK(pthread_create(&threads[i], NULL, add_by_exchange, &counter) == 0);
	for (unsigned i = 0; i < EXCHANGE_THREADS; ++i)
		CHECK(pthread_join(threads[i], NULL) == 0);
	CHECK(pthread_join(writer, NULL) == 0);
	uint64_t total = 0;
	CHECK(emu_arm64_vm_read(&vm, counter.address, &total, sizeof(total), false));
	CHECK(total == (uint64_t)EXCHANGE_THREADS * EXCHANGE_INCREMENTS);
	CHECK(emu_arm64_vm_unmap(&vm, counter.address, 2 * page) == 0);
	emu_arm64_vm_destroy(&vm);
}

struct futex_test {
	struct emu_arm64_vm* vm;
	uintptr_t address;
	struct timespec deadline;
	long result;
};

static void* wait_on_guest_word(void* context)
{
	struct futex_test* test = context;
	test->result = emu_arm64_vm_futex_wait(test->vm, test->address, FUTEX_PRIVATE_FLAG, 0, &test->deadline,
		CLOCK_MONOTONIC);
	return NULL;
}

static void test_futex_unmap(size_t page)
{
	struct emu_arm64_vm vm = EMU_ARM64_VM_INITIALIZER;
	long mapped = emu_arm64_vm_map(&vm, 0, page, PROT_READ | PROT_WRITE,
		MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	CHECK(mapped > 0);
	struct futex_test test = { .vm = &vm, .address = mapped };
	CHECK(clock_gettime(CLOCK_MONOTONIC, &test.deadline) == 0);
	test.deadline.tv_sec += 4;
	const long mismatch = emu_arm64_vm_futex_wait(&vm, mapped, FUTEX_PRIVATE_FLAG, 1, &test.deadline, CLOCK_MONOTONIC);
	if (mismatch != -ENOSYS) {
		CHECK(mismatch == -EAGAIN);
		pthread_t thread;
		CHECK(pthread_create(&thread, NULL, wait_on_guest_word, &test) == 0);

		for (;;) {
			pthread_mutex_lock(&vm.wait_lock);
			bool registered = vm.waiters != NULL;
			pthread_mutex_unlock(&vm.wait_lock);
			if (registered)
				break;
			struct timespec now;
			CHECK(clock_gettime(CLOCK_MONOTONIC, &now) == 0);
			CHECK(now.tv_sec < test.deadline.tv_sec);
			sched_yield();
		}
		CHECK(emu_arm64_vm_unmap(&vm, mapped, page) == 0);
		CHECK(pthread_join(thread, NULL) == 0);
		CHECK(test.result == -EINTR);
	} else {
		CHECK(emu_arm64_vm_unmap(&vm, mapped, page) == 0);
	}
	CHECK(emu_arm64_vm_futex_wake(&vm, mapped, FUTEX_PRIVATE_FLAG, 1, FUTEX_BITSET_MATCH_ANY) == -EFAULT);
	emu_arm64_vm_destroy(&vm);
}

static void test_syscall_buffers(size_t page)
{
	struct emu_arm64_vm vm = EMU_ARM64_VM_INITIALIZER;
	const int rw = PROT_READ | PROT_WRITE;
	const long mapped = emu_arm64_vm_map(&vm, 0, page * 2, rw,
		MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	CHECK(mapped > 0);
	const uintptr_t address = (uintptr_t)mapped;
	const uintptr_t boundary = address + page;
	const char path[] = "abc";
	char copy[sizeof(path)];
	CHECK(emu_arm64_vm_write(&vm, boundary - 1, path, sizeof(path)));
	CHECK(emu_arm64_vm_protect(&vm, boundary, page, PROT_READ) == 0);
	CHECK(emu_arm64_vm_read_string(&vm, boundary - 1, copy, sizeof(copy)) == 0);
	CHECK(memcmp(copy, path, sizeof(copy)) == 0);
	CHECK(emu_arm64_vm_read_string(&vm, boundary - 1, copy, sizeof(copy) - 1) == -ENAMETOOLONG);

	const struct emu_arm64_vm_output outputs[] = {
		{ boundary - 1, "x", 1 },
		{ boundary, "y", 1 },
	};
	CHECK(!emu_arm64_vm_write_outputs(&vm, outputs, 2));
	CHECK(emu_arm64_vm_read(&vm, boundary - 1, copy, 2, false));
	CHECK(memcmp(copy, "ab", 2) == 0);
	CHECK(emu_arm64_vm_protect(&vm, boundary, page, rw) == 0);
	CHECK(emu_arm64_vm_write_outputs(&vm, outputs, 2));
	CHECK(emu_arm64_vm_read(&vm, boundary - 1, copy, 2, false));
	CHECK(memcmp(copy, "xy", 2) == 0);
	CHECK(emu_arm64_vm_unmap(&vm, boundary, page) == 0);
	CHECK(emu_arm64_vm_read_string(&vm, boundary - 1, copy, sizeof(copy)) == -EFAULT);
	CHECK(emu_arm64_vm_unmap(&vm, address, page) == 0);
	emu_arm64_vm_destroy(&vm);
}

static void test_anonymous_placement(void)
{
	struct emu_arm64_vm vm = EMU_ARM64_VM_INITIALIZER;
	const size_t page = EMU_ARM64_PAGE_SIZE;
	const int flags = MAP_PRIVATE | MAP_ANONYMOUS;
	const long first = emu_arm64_vm_map(&vm, 0, page, PROT_READ | PROT_WRITE, flags, -1, 0);
	CHECK(first > 0 && (uint64_t)first < EMU_ARM64_ANON_LIMIT);
	CHECK(((uintptr_t)first & (page - 1)) == 0);
	const uint64_t marker = UINT64_C(0x7f61726d36347f00);
	CHECK(emu_arm64_vm_write(&vm, first, &marker, sizeof(marker)));

	const long other = emu_arm64_vm_map(&vm, first, page, PROT_READ | PROT_WRITE, flags, -1, 0);
	CHECK(other > 0 && other != first && (uint64_t)other < EMU_ARM64_ANON_LIMIT);
	CHECK(((uintptr_t)other & (page - 1)) == 0);
	uint64_t saved = 0;
	CHECK(emu_arm64_vm_read(&vm, first, &saved, sizeof(saved), false) && saved == marker);

	CHECK(emu_arm64_vm_unmap(&vm, first, page) == 0);
	CHECK(emu_arm64_vm_map(&vm, first, page, PROT_READ, flags, -1, 0) == first);
	CHECK(emu_arm64_vm_unmap(&vm, first, page) == 0);
	CHECK(emu_arm64_vm_unmap(&vm, other, page) == 0);

	uint64_t* native = mmap(NULL, page, PROT_READ | PROT_WRITE, flags, -1, 0);
	CHECK(native != MAP_FAILED);
	*native = marker;
	const long relocated = emu_arm64_vm_map(&vm, (uintptr_t)native, page, PROT_READ, flags, -1, 0);
	CHECK(relocated > 0 && (uintptr_t)relocated != (uintptr_t)native);
	CHECK((uint64_t)relocated < EMU_ARM64_ANON_LIMIT && *native == marker);
	CHECK(emu_arm64_vm_unmap(&vm, relocated, page) == 0);
	CHECK(munmap(native, page) == 0);
	emu_arm64_vm_destroy(&vm);
}

// dyld maps a shared cache at a fixed address: mappings that ask for no address stay out of the shared region, wherever
// the first one goes, and also when the search starts again at the beginning of the range.
static void test_anonymous_outside_shared_region(void)
{
	const size_t page = EMU_ARM64_PAGE_SIZE;
	const int flags = MAP_PRIVATE | MAP_ANONYMOUS;
	unsigned inside = 0;
	for (unsigned i = 0; i < 2000; i++) {
		struct emu_arm64_vm vm = EMU_ARM64_VM_INITIALIZER;
		if (i % 2)
			vm.next_anonymous = EMU_ARM64_ANON_LIMIT;
		else if (i)
			vm.next_anonymous = EMU_ARM64_ANON_BASE + (EMU_ARM64_ANON_LIMIT - EMU_ARM64_ANON_BASE) / 2000 / page * page * i;
		const long mapped = emu_arm64_vm_map(&vm, 0, page, PROT_READ, flags, -1, 0);
		CHECK(mapped > 0);
		inside += (uint64_t)mapped + page > EMU_ARM64_SHARED_REGION_START && (uint64_t)mapped < EMU_ARM64_SHARED_REGION_END;
		CHECK(emu_arm64_vm_unmap(&vm, mapped, page) == 0);
		emu_arm64_vm_destroy(&vm);
	}
	CHECK(inside == 0);
}

// Translations are kept by address: the first mapping goes to the same place in every process until the next boot.
static void test_same_place_in_every_process(void)
{
	long mapped[2] = {0};
	for (unsigned i = 0; i < 2; i++) {
		struct emu_arm64_vm vm = EMU_ARM64_VM_INITIALIZER;
		mapped[i] = emu_arm64_vm_map(&vm, 0, EMU_ARM64_PAGE_SIZE, PROT_READ, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
		CHECK(mapped[i] > 0);
		CHECK(emu_arm64_vm_unmap(&vm, mapped[i], EMU_ARM64_PAGE_SIZE) == 0);
		emu_arm64_vm_destroy(&vm);
	}
	CHECK(mapped[0] == mapped[1]);
}

// Hints reach the host's memory, for guest mappings only, and translations of code that loses its contents are dropped.
static void test_advice(void)
{
	struct invalidation event = {0};
	struct emu_arm64_vm vm = EMU_ARM64_VM_INITIALIZER;
	vm.invalidate = invalidate;
	vm.context = &event;
	const size_t page = EMU_ARM64_PAGE_SIZE;
	const int flags = MAP_PRIVATE | MAP_ANONYMOUS;
	const long mapped = emu_arm64_vm_map(&vm, 0, 4 * page, PROT_READ | PROT_WRITE, flags, -1, 0);
	CHECK(mapped > 0);
	const uintptr_t address = (uintptr_t)mapped;
	char* const memory = (char*)address;
	memset(memory, 1, 4 * page);
	unsigned invalidations = event.count;

	// MADV_DONTNEED of Linux drops the contents at once
	CHECK(emu_arm64_vm_advise(&vm, address + page, page, MADV_DONTNEED) == 0);
	CHECK(memory[page - 1] == 1 && memory[page] == 0 && memory[2 * page - 1] == 0 && memory[2 * page] == 1);
	CHECK(event.count == invalidations);
	// memory written after MADV_FREE keeps what was written
	CHECK(emu_arm64_vm_advise(&vm, address, page, MADV_FREE) == 0);
	memory[0] = 2;
	CHECK(emu_arm64_vm_advise(&vm, address, 4 * page, MADV_WILLNEED) == 0);
	CHECK(memory[0] == 2);

	CHECK(emu_arm64_vm_advise(&vm, address + 1, page, MADV_FREE) == -EINVAL);
	CHECK(emu_arm64_vm_advise(&vm, address, page, -1) == -EINVAL);
	CHECK(emu_arm64_vm_advise(&vm, address, 0, MADV_FREE) == 0);

	// code
	CHECK(emu_arm64_vm_protect(&vm, address + 3 * page, page, PROT_READ | PROT_EXEC) == 0);
	invalidations = event.count;
	CHECK(emu_arm64_vm_advise(&vm, address + 2 * page, 2 * page, MADV_DONTNEED) == 0);
	CHECK(event.count == invalidations + 1 && event.address == address + 3 * page && event.size == page);
	CHECK(emu_arm64_vm_advise(&vm, address + 3 * page, page, MADV_WILLNEED) == 0);
	CHECK(event.count == invalidations + 1);

	// A hole is an error, the rest of the range gets the hint all the same. What the host has there is left alone.
	memset(memory, 1, 3 * page);
	CHECK(emu_arm64_vm_unmap(&vm, address + page, page) == 0);
	char* const host = mmap(memory + page, page, PROT_READ | PROT_WRITE, flags | MAP_FIXED, -1, 0);
	CHECK(host == memory + page);
	host[0] = 3;
	CHECK(emu_arm64_vm_advise(&vm, address, 3 * page, MADV_DONTNEED) == -ENOMEM);
	CHECK(memory[0] == 0 && memory[2 * page] == 0 && host[0] == 3);
	CHECK(munmap(host, page) == 0);
	CHECK(emu_arm64_vm_unmap(&vm, address, 4 * page) == 0);
	emu_arm64_vm_destroy(&vm);
}

static void test_fork_advice(size_t page)
{
	struct invalidation event = {0};
	struct emu_arm64_vm vm = EMU_ARM64_VM_INITIALIZER;
	vm.invalidate = invalidate;
	vm.context = &event;
	const int flags = MAP_PRIVATE | MAP_ANONYMOUS;
	const long mapped = emu_arm64_vm_map(&vm, 0, 5 * page, PROT_READ | PROT_WRITE, flags, -1, 0);
	CHECK(mapped > 0);
	const uintptr_t address = (uintptr_t)mapped;
	const uintptr_t excluded = address + page;
	CHECK(emu_arm64_vm_advise(&vm, excluded + 1, page, MADV_DONTFORK) == -EINVAL);
	CHECK(emu_arm64_vm_advise(&vm, address + 5 * page, page, MADV_DONTFORK) == -ENOMEM);
	CHECK(emu_arm64_vm_advise(&vm, excluded, 3 * page - 1, MADV_DONTFORK) == 0);
	CHECK(emu_arm64_vm_protect(&vm, address, 5 * page, PROT_READ) == 0);
	CHECK(emu_arm64_vm_advise(&vm, address + 2 * page, page, MADV_DOFORK) == 0);
	CHECK(emu_arm64_vm_map(&vm, address + 3 * page, page, PROT_READ,
		flags | MAP_FIXED, -1, 0) == (long)(address + 3 * page));
	CHECK(emu_arm64_vm_access(&vm, address, 5 * page, PROT_READ));
	const unsigned invalidations = event.count;

	emu_arm64_vm_fork_lock(&vm);
	const pid_t child = fork();
	emu_arm64_vm_fork_finish(&vm, child == 0);
	CHECK(child >= 0);
	if (child == 0) {
		unsigned char residency;
		CHECK(mincore((void*)excluded, page, &residency) == -1 && errno == ENOMEM);
		CHECK(!emu_arm64_vm_access(&vm, excluded, page, PROT_NONE));
		CHECK(emu_arm64_vm_access(&vm, address, page, PROT_READ));
		CHECK(emu_arm64_vm_access(&vm, address + 2 * page, 3 * page, PROT_READ));
		CHECK(event.count == invalidations + 1 && event.address == excluded && event.size == page);
		_exit(0);
	}
	int status;
	CHECK(waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0);
	CHECK(emu_arm64_vm_access(&vm, address, 5 * page, PROT_READ));
	CHECK(event.count == invalidations);
	CHECK(emu_arm64_vm_unmap(&vm, address, 5 * page) == 0);
	emu_arm64_vm_destroy(&vm);
}

// Copies need the mappings only to stay as they are: they finish while another thread holds the lock shared.
static void test_copies_share_the_lock(size_t page)
{
	struct emu_arm64_vm vm = EMU_ARM64_VM_INITIALIZER;
	uint64_t owner;
	char* initial = calloc(1, page);
	CHECK(initial);
	memcpy(initial, "abcd", 4);
	const long start = emu_arm64_vm_map_owned(&vm, page, initial, PROT_READ | PROT_WRITE, &owner);
	free(initial);
	CHECK(start > 0);
	const uintptr_t address = (uintptr_t)start;
	char copy[5] = "";
	const struct emu_arm64_vm_output outputs[] = { { address, "x", 1 }, { address + 1, "y", 1 } };
	const struct iovec to = { (void*)(address + 8), 5 }, from = { (void*)address, 5 };

	alarm(20); // an exclusive lock would wait forever
	CHECK(pthread_rwlock_rdlock(&vm.lock) == 0);
	CHECK(emu_arm64_vm_write_outputs(&vm, outputs, 2));
	CHECK(emu_arm64_vm_write_owned(&vm, address + 2, "z", 1, owner));
	CHECK(emu_arm64_vm_read_vectors(&vm, &to, 1, &from, 1, SIZE_MAX) == 5);
	CHECK(pthread_rwlock_unlock(&vm.lock) == 0);
	alarm(0);

	CHECK(emu_arm64_vm_read(&vm, address + 8, copy, sizeof(copy), false) && strcmp(copy, "xyzd") == 0);
	CHECK(emu_arm64_vm_unmap(&vm, address, page) == 0);
	emu_arm64_vm_destroy(&vm);
}

static void test_owned_memory(size_t page)
{
	struct emu_arm64_vm vm = EMU_ARM64_VM_INITIALIZER;
	const int rw = PROT_READ | PROT_WRITE;
	uint64_t owner;
	const long start = emu_arm64_vm_map_owned(&vm, 2 * page, NULL, rw, &owner);
	CHECK(start > 0);
	const int value = 42;
	int readback;
	CHECK(emu_arm64_vm_write_owned(&vm, start, &value, sizeof(value), owner));
	CHECK(emu_arm64_vm_read_owned(&vm, start, &readback, sizeof(readback), owner) && readback == value);

	const uintptr_t replacement = start + page;
	CHECK(emu_arm64_vm_map(&vm, replacement, page, rw, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0) ==
		(long)replacement);
	CHECK(!emu_arm64_vm_read_owned(&vm, replacement, &readback, sizeof(readback), owner));
	CHECK(!emu_arm64_vm_write_owned(&vm, replacement, &value, sizeof(value), owner));
	CHECK(emu_arm64_vm_unmap_owned(&vm, start, 2 * page, owner) == 0);
	CHECK(!emu_arm64_vm_access(&vm, start, page, PROT_READ));
	CHECK(emu_arm64_vm_read(&vm, replacement, &readback, sizeof(readback), false) && readback == 0);
	CHECK(emu_arm64_vm_unmap(&vm, replacement, page) == 0);
	emu_arm64_vm_destroy(&vm);
}

int main(void)
{
	test_anonymous_placement();
	test_anonymous_outside_shared_region();
	test_same_place_in_every_process();
	test_advice();
	struct invalidation event = {0};
	struct emu_arm64_vm vm = EMU_ARM64_VM_INITIALIZER;
	vm.invalidate = invalidate;
	vm.context = &event;
	const size_t page = (size_t)sysconf(_SC_PAGESIZE);
	const int flags = MAP_PRIVATE | MAP_ANONYMOUS;
	const int rw = PROT_READ | PROT_WRITE;

	long mapped = emu_arm64_vm_map(&vm, 0, page * 3, rw, flags, -1, 0);
	CHECK(mapped > 0 && mapped % EMU_ARM64_PAGE_SIZE == 0);
	uintptr_t addr = (uintptr_t)mapped;
	CHECK(emu_arm64_vm_access(&vm, addr, page * 3, rw));
	CHECK(!emu_arm64_vm_access(&vm, addr, page, PROT_EXEC));
	CHECK(!emu_arm64_vm_access(&vm, UINTPTR_MAX - 2, 8, rw));
	CHECK(event.count == 0);

	CHECK(emu_arm64_vm_protect(&vm, addr + page, page, PROT_EXEC) == 0);
	CHECK(event.count == 1 && event.address == addr + page && event.size == page);
	CHECK(emu_arm64_vm_access(&vm, addr + page, page, PROT_EXEC));
	CHECK(!emu_arm64_vm_access(&vm, addr + page, page, PROT_READ));
	CHECK(!emu_arm64_vm_access(&vm, addr, page * 3, rw));
	CHECK(emu_arm64_vm_access(&vm, addr + 2 * page, page, rw));

	CHECK(emu_arm64_vm_map(&vm, addr + page, page, rw, flags | MAP_FIXED_NOREPLACE, -1, 0) == -EEXIST);
	CHECK(emu_arm64_vm_map(&vm, addr + page, page, rw, flags | MAP_FIXED, -1, 0) == (long)(addr + page));
	CHECK(event.count == 2 && emu_arm64_vm_access(&vm, addr, page * 3, rw));

	CHECK(emu_arm64_vm_unmap(&vm, addr + page, page) == 0);
	CHECK(event.count == 3 && !emu_arm64_vm_access(&vm, addr, page * 3, PROT_NONE));
	CHECK(emu_arm64_vm_protect(&vm, addr, page * 3, PROT_READ) == -ENOMEM);
	CHECK(event.count == 3 && emu_arm64_vm_access(&vm, addr, page, rw));

	// Occupy a guest hole from the host and prove guest MAP_FIXED and
	// munmap cannot replace or free that host page.
	int* host = mmap((void*)(addr + page), page, rw, flags | MAP_FIXED_NOREPLACE, -1, 0);
	CHECK((uintptr_t)host == addr + page);
	*host = 27;
	CHECK(emu_arm64_vm_map(&vm, (uintptr_t)host, page, rw, flags | MAP_FIXED, -1, 0) == -EEXIST);
	CHECK(emu_arm64_vm_unmap(&vm, addr, page * 3) == 0);
	CHECK(!emu_arm64_vm_access(&vm, addr, page, PROT_NONE));
	CHECK(event.count == 5 && *host == 27);
	CHECK(munmap(host, page) == 0);
	emu_arm64_vm_destroy(&vm);
	test_concurrent_access(page);
	test_concurrent_exchanges(page);
	test_futex_unmap(page);
	test_syscall_buffers(page);
	test_fork_advice(page);
	test_copies_share_the_lock(page);
	test_owned_memory(page);
	return 0;
}
