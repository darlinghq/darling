/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * vm_remap() with copy == FALSE shares a range whatever its protection is, as a W^X runtime does when it maps a
 * second view of a partly committed code reservation, also while other threads commit neighbouring pages.
 */
#include <mach/mach.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FAIL: %s (line %d)\n", #x, __LINE__); return 1; } } while (0)

static size_t page;
static atomic_bool stop;

static kern_return_t remap(const void* source, size_t size, char** view)
{
	vm_address_t address = 0;
	vm_prot_t current, maximum;
	kern_return_t kr = vm_remap(mach_task_self(), &address, size, 0, VM_FLAGS_ANYWHERE, mach_task_self(),
		(vm_address_t)source, FALSE, &current, &maximum, VM_INHERIT_DEFAULT);
	*view = (char*)address;
	return kr;
}

/* A reservation of `pages` pages of which the first `committed` are readable and writable. */
static char* reserve(size_t pages, size_t committed)
{
	char* base = mmap(NULL, pages * page, PROT_NONE, MAP_PRIVATE | MAP_ANON, -1, 0);
	if (base == MAP_FAILED || (committed && mprotect(base, committed * page, PROT_READ | PROT_WRITE)))
		return NULL;
	return base;
}

/* The pages not committed yet keep their protection, and once committed are shared by both views. */
static int partly_committed(size_t committed)
{
	const size_t pages = 8, size = pages * page;
	char* base = reserve(pages, committed);
	char* view;
	CHECK(base);
	if (committed)
		memset(base, 'c', committed * page);
	CHECK(remap(base, size, &view) == KERN_SUCCESS);
	for (size_t i = 0; i < committed; i++)
		CHECK(view[i * page] == 'c');
	CHECK(mprotect(base, size, PROT_READ | PROT_WRITE) == 0);
	CHECK(mprotect(view, size, PROT_READ | PROT_WRITE) == 0);
	base[(pages - 1) * page] = 'a';
	CHECK(view[(pages - 1) * page] == 'a');
	view[committed * page] = 'b';
	CHECK(base[committed * page] == 'b');
	CHECK(munmap(view, size) == 0);
	CHECK(munmap(base, size) == 0);
	return 0;
}

static void* commit_next_door(void* address)
{
	while (!atomic_load(&stop)) {
		mprotect(address, page, PROT_READ | PROT_WRITE);
		mprotect(address, page, PROT_NONE);
	}
	return NULL;
}

/* The range keeps being remapped while the protection of the page right after it changes. */
static int neighbour_changes(void)
{
	const size_t pages = 4;
	for (int i = 0; i < 1000; i++) {
		char* base = reserve(pages + 1, 2);
		char* view;
		pthread_t thread;
		CHECK(base);
		base[0] = 'n';
		atomic_store(&stop, 0);
		CHECK(pthread_create(&thread, NULL, commit_next_door, base + pages * page) == 0);
		kern_return_t kr = remap(base, pages * page, &view);
		atomic_store(&stop, 1);
		CHECK(pthread_join(thread, NULL) == 0);
		if (kr != KERN_SUCCESS) {
			fprintf(stderr, "vm_remap: %d in round %d\n", kr, i);
			return 1;
		}
		CHECK(view[0] == 'n');
		CHECK(munmap(view, pages * page) == 0);
		CHECK(munmap(base, (pages + 1) * page) == 0);
	}
	return 0;
}

int main(void)
{
	page = getpagesize();
	CHECK(partly_committed(0) == 0);
	puts("PASS: a range without access is remapped");
	CHECK(partly_committed(3) == 0);
	puts("PASS: a partly committed range is remapped");
	CHECK(neighbour_changes() == 0);
	puts("PASS: a range is remapped while the protection next to it changes");
	return 0;
}
