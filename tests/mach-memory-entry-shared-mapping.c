// Copyright (C) 2026 Lubos Dolezel
//
// A named memory entry made for a range of a shared mapping (MAP_SHARED of a shared memory object or of a file
// the task has open) names the memory that mapping shows, so that a mapping of the entry sees the same
// pages and a change through either is visible through the other. An entry made for a range of private
// memory keeps sharing the range with the task (the entry's mapping replaces it), and an entry for a private
// mapping of a file holds a snapshot of the file's contents.
#include <fcntl.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#define CHECK(expr) do { \
	if (!(expr)) { \
		fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #expr); \
		return 1; \
	} \
} while (0)

static size_t g_page;

static int makeAndMapEntry(void *region, size_t length, char **mapped)
{
	memory_object_size_t size = length;
	mach_port_t entry = MACH_PORT_NULL;
	mach_vm_address_t address = 0;

	if (mach_make_memory_entry_64(mach_task_self(), &size, (memory_object_offset_t)(uintptr_t) region, VM_PROT_READ | VM_PROT_WRITE, &entry, MACH_PORT_NULL) != KERN_SUCCESS)
		return 1;
	if (mach_vm_map(mach_task_self(), &address, size, 0, VM_FLAGS_ANYWHERE, entry, 0, FALSE, VM_PROT_READ | VM_PROT_WRITE, VM_PROT_READ | VM_PROT_WRITE, VM_INHERIT_NONE) != KERN_SUCCESS)
		return 1;
	*mapped = (char *) address;
	return 0;
}

// the shared (non-private) kinds of mapping
static int checkSharedBothWays(const char *what, void *region, size_t length)
{
	char *mapped = NULL;

	strcpy(region, "before");
	if (makeAndMapEntry(region, length, &mapped) != 0)
	{
		fprintf(stderr, "FAIL %s: no entry or mapping\n", what);
		return 1;
	}
	if (strcmp(mapped, "before") != 0)
	{
		fprintf(stderr, "FAIL %s: the entry lost the contents\n", what);
		return 1;
	}
	mapped[0] = 'B';
	if (strcmp(region, "Before") != 0)
	{
		fprintf(stderr, "FAIL %s: a change through the entry is not seen in the mapping (%s)\n", what, (char *) region);
		return 1;
	}
	((char *) region)[1] = 'E';
	if (strcmp(mapped, "BEfore") != 0)
	{
		fprintf(stderr, "FAIL %s: a change in the mapping is not seen through the entry (%s)\n", what, mapped);
		return 1;
	}
	return 0;
}

int main(void)
{
	g_page = (size_t) getpagesize();
	size_t length = 4 * g_page;

	// anonymous shared memory has no object to name: the entry holds the contents the range had
	void *anonymous = mmap(NULL, length, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANON, -1, 0);
	CHECK(anonymous != MAP_FAILED);
	strcpy(anonymous, "before");
	char *mapped = NULL;
	CHECK(makeAndMapEntry(anonymous, length, &mapped) == 0);
	CHECK(strcmp(mapped, "before") == 0);

	// a shared memory object
	char name[64];
	snprintf(name, sizeof(name), "/memory-entry-shared.%d", (int) getpid());
	int object = shm_open(name, O_RDWR | O_CREAT | O_EXCL, 0600);
	CHECK(object >= 0);
	shm_unlink(name);
	CHECK(ftruncate(object, (off_t) length) == 0);
	void *shm = mmap(NULL, length, PROT_READ | PROT_WRITE, MAP_SHARED, object, 0);
	CHECK(shm != MAP_FAILED);
	CHECK(checkSharedBothWays("shared memory object", shm, length) == 0);

	// a range that starts after the first page of the object
	char *second = (char *) shm + g_page;
	strcpy(second, "second");
	CHECK(makeAndMapEntry(second, g_page, &mapped) == 0);
	CHECK(strcmp(mapped, "second") == 0);
	mapped[0] = 'S';
	CHECK(strcmp(second, "Second") == 0);
	CHECK(strncmp(shm, "BEfore", 6) == 0);

	// a shared mapping of a file
	char path[] = "/tmp/memory-entry-shared.XXXXXX";
	int file = mkstemp(path);
	CHECK(file >= 0);
	unlink(path);
	CHECK(ftruncate(file, (off_t) length) == 0);
	void *shared = mmap(NULL, length, PROT_READ | PROT_WRITE, MAP_SHARED, file, 0);
	CHECK(shared != MAP_FAILED);
	CHECK(checkSharedBothWays("shared file mapping", shared, length) == 0);
	char contents[8] = {0};
	CHECK(pread(file, contents, 6, 0) == 6 && memcmp(contents, "BEfore", 6) == 0);

	// a private mapping of the file: the entry holds a snapshot (the mapping is not shared)
	void *private = mmap(NULL, length, PROT_READ | PROT_WRITE, MAP_PRIVATE, file, 0);
	CHECK(private != MAP_FAILED);
	CHECK(memcmp(private, "BEfore", 6) == 0);
	CHECK(makeAndMapEntry(private, length, &mapped) == 0);
	CHECK(memcmp(mapped, "BEfore", 6) == 0);
	mapped[0] = 'x';
	CHECK(pread(file, contents, 6, 0) == 6 && memcmp(contents, "BEfore", 6) == 0);

	// private anonymous memory is shared with the task by the entry
	void *plain = mmap(NULL, length, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
	CHECK(plain != MAP_FAILED);
	strcpy(plain, "plain");
	CHECK(makeAndMapEntry(plain, length, &mapped) == 0);
	CHECK(strcmp(mapped, "plain") == 0);
	mapped[0] = 'P';
	CHECK(strcmp(plain, "Plain") == 0);

	printf("ok\n");
	return 0;
}
