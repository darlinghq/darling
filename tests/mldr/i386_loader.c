#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

// Host-side test of mldr's i386 path on an aarch64 host: the real 32-bit loader (loader.c) and stack builder (stack.c),
// with fex_space32_setup() and the guest allocator, on a small Mach-O image the test writes. Nothing is run: it checks
// what the guest would find, in memory below 4 GiB: the image where its segments say, the commpage at 0xffff0000, and the
// entry stack with copies of the argument and environment strings (the originals are on the host's stack, above 4 GiB).
// Each case runs in a child process, as the loader exits on a failed mapping.

#include <fcntl.h>
#include <sys/wait.h>
#include "fex/fex_bridge.h"
#include "fex/fex_guest_alloc32.h"
#include "i386_loader_stubs.h"

#define GEN_32BIT
#include "loader.c"
#include "stack.c"
#undef GEN_32BIT

#define SKIP_STATUS 77
#define HEADER_ADDRESS 0x300000u
#define DATA_ADDRESS   0x400000u
#define DATA_ENTRY     0x400010u
#define UNIT           0x10000u // alignment that suits every host page size

// fex_elfcalls32.c copies the guest's stack arguments with this; nothing here calls an elf_calls entry.
int fex_copy_from_guest(void* dst, const void* guest, size_t len)
{
	memcpy(dst, guest, len);
	return 0;
}

static int failures;

static void check(int ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failures++;
}

static void put32(uint8_t* p, uint32_t v)
{
	memcpy(p, &v, sizeof(v));
}

// A Mach-O i386 executable: the header page (file offset 0) at HEADER_ADDRESS, a data segment at DATA_ADDRESS whose
// first bytes are "image!" and whose end is zero-fill (vmsize larger than the file part), and LC_UNIXTHREAD at DATA_ENTRY.
static void write_image(const char* path, int32_t cputype)
{
	uint8_t image[3 * UNIT];
	memset(image, 0, sizeof(image));
	uint8_t* p = image;
	uint32_t* h = (uint32_t*)p;
	h[0] = MH_MAGIC;
	h[1] = (uint32_t)cputype;
	h[2] = 3;
	h[3] = MH_EXECUTE;
	h[4] = 3;
	h[5] = 2 * 56 + 80;
	h[6] = 0;
	p += 28;
	const struct { const char* name; uint32_t vmaddr, vmsize, fileoff, filesize; int prot; } segs[2] = {
		{ "__TEXT", HEADER_ADDRESS, UNIT, 0, UNIT, 1 },
		{ "__DATA", DATA_ADDRESS, 2 * UNIT, UNIT, 0x20, 3 },
	};
	for (int i = 0; i < 2; i++) {
		put32(p, LC_SEGMENT);
		put32(p + 4, 56);
		strncpy((char*)p + 8, segs[i].name, 16);
		put32(p + 24, segs[i].vmaddr);
		put32(p + 28, segs[i].vmsize);
		put32(p + 32, segs[i].fileoff);
		put32(p + 36, segs[i].filesize);
		put32(p + 40, (uint32_t)segs[i].prot);
		put32(p + 44, (uint32_t)segs[i].prot);
		p += 56;
	}
	put32(p, LC_UNIXTHREAD);
	put32(p + 4, 80);
	put32(p + 8, 1);
	put32(p + 12, 16);
	put32(p + 16 + 4 * 10, DATA_ENTRY); // eip
	memcpy(image + UNIT, "image!", 7);
	memset(image + UNIT + 0x20, 0xaa, UNIT - 0x20); // file bytes past filesize: must not show through
	FILE* f = fopen(path, "wb");
	if (!f || fwrite(image, 1, sizeof(image), f) != sizeof(image) || fclose(f) != 0)
		exit(3);
}

static int open_image(const char* path, int32_t cputype)
{
	write_image(path, cputype);
	return open(path, O_RDONLY);
}

static bool streq_at(uint32_t guest_address, const char* s)
{
	return strcmp((const char*)(uintptr_t)guest_address, s) == 0;
}

// The whole path in one child: load, lay out the stack, look at the result. Returns 0 when all is as expected, else a
// number naming the first thing that is not.
static int whole_path(uintptr_t unused)
{
	(void)unused;
	static char* args[] = { "/guest/prog", "one", "two", NULL };
	static char* env[] = { "HELLO=world", "FOO=bar", NULL };
	struct load_results lr;
	memset(&lr, 0, sizeof(lr));
	lr.argc = 3;
	lr.argv = args;
	lr.envc = 2;
	lr.envp = env;
	lr.kernfd = 77;
	lr.lifetime_pipe = -1;

	int fd = open_image("image.macho", CPU_TYPE_X86);
	load32(fd, false, &lr);
	if (!lr.emulated_i386 || !lr._32on64 || lr.emulated_x86_64 || lr.cputype != CPU_TYPE_X86)
		return 1;
	if (lr.entry_point != DATA_ENTRY || lr.mh != HEADER_ADDRESS)
		return 2;
	if (*(uint32_t*)HEADER_ADDRESS != MH_MAGIC || strcmp((const char*)DATA_ADDRESS, "image!") != 0)
		return 3;
	// the zero-fill: past the file part, including the rest of the page the file part ends in
	const volatile uint8_t* data = (const volatile uint8_t*)DATA_ADDRESS;
	for (uint32_t i = 0x20; i < 2 * UNIT; i += 0x101)
		if (data[i] != 0)
			return 4;
	if (lr.stack_top != 0xffff0000u || lr.stack_map_size < 15 * (size_t)sysconf(_SC_PAGESIZE))
		return 5;
	if (strcmp((const char*)0xffff0000u, "commpage 32-bit") != 0)
		return 6;

	// mapped by the guest's allocator, so the guest owns the image and not the commpage
	struct fex_guest_space32* space = fex_guest32_default();
	if (fex_guest32_check_range(space, DATA_ADDRESS, UNIT) != 0)
		return 7;
	if (fex_guest32_check_range(space, 0xffff0000u, 4096) == 0)
		return 8;
	if (fex_guest32_munmap(space, DATA_ADDRESS, 2 * UNIT) != 0)
		return 9;
	if (fex_guest32_mmap(space, DATA_ADDRESS, UNIT, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) != DATA_ADDRESS)
		return 10;

	setup_stack32("/guest/prog", &lr);
	const uint32_t* sp = (const uint32_t*)lr.stack_top;
	if ((uintptr_t)sp >= 0xffff0000u || ((uintptr_t)sp & 3) != 0)
		return 11;
	if (sp[0] != HEADER_ADDRESS || sp[1] != 3)
		return 12;
	const uint32_t* argv = &sp[2];
	const uint32_t* envp = argv + 3 + 1;
	const uint32_t* apple = envp + 2 + 1;
	const uint32_t lo = (uint32_t)(uintptr_t)sp, hi = 0xffff0000u;
	for (int i = 0; i < 3; i++)
		if (argv[i] <= lo || argv[i] >= hi)
			return 13;
	for (int i = 0; i < 2; i++)
		if (envp[i] <= lo || envp[i] >= hi)
			return 14;
	if (!streq_at(argv[0], "/guest/prog") || !streq_at(argv[1], "one") || !streq_at(argv[2], "two") || argv[3] != 0)
		return 15;
	if (!streq_at(envp[0], "HELLO=world") || !streq_at(envp[1], "FOO=bar") || envp[2] != 0)
		return 16;
	int exepath = 0, kernfd = 0;
	unsigned long elfcalls = 0;
	for (int n = 0; apple[n]; n++) {
		const char* s = (const char*)(uintptr_t)apple[n];
		exepath |= strncmp(s, "executable_path=", 16) == 0 && strstr(s, "/guest/prog") != NULL;
		kernfd |= strcmp(s, "kernfd=77") == 0;
		if (strncmp(s, "elf_calls=", 10) == 0)
			elfcalls = strtoul(s + 10, NULL, 16);
	}
	if (!exepath || !kernfd)
		return 17;
	// the table of 32-bit pointers to guest stubs, not the host's table (its function pointers are above 4 GiB)
	if (elfcalls == 0 || elfcalls >= 0xffff0000ul || (const void*)elfcalls == (const void*)&_elfcalls)
		return 18;
	const uint32_t* table = (const uint32_t*)elfcalls;
	for (unsigned i = 0; i < DARLING_FEX_ELFCALL_COUNT; i++) {
		const uint8_t* stub = (const uint8_t*)(uintptr_t)table[i];
		if (table[i] == 0 || stub[0] != 0xb8 || stub[5] != 0xcd || stub[6] != 0x80)
			return 19;
	}
	return 0;
}

static int in_child(int (*fn)(uintptr_t), uintptr_t arg)
{
	fflush(stdout);
	pid_t pid = fork();
	if (pid == 0) {
		freopen("/dev/null", "w", stderr);
		_exit(fn(arg));
	}
	int status;
	waitpid(pid, &status, 0);
	return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

static int wrong_cputype(uintptr_t unused)
{
	(void)unused;
	struct load_results lr;
	memset(&lr, 0, sizeof(lr));
	load32(open_image("image.macho", CPU_TYPE_ARM), false, &lr); // exits
	return 0;
}

static int occupied_segment(uintptr_t unused)
{
	(void)unused;
	struct load_results lr;
	memset(&lr, 0, sizeof(lr));
	if (mmap((void*)DATA_ADDRESS, UNIT, PROT_READ, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) != (void*)DATA_ADDRESS)
		return 3;
	load32(open_image("image.macho", CPU_TYPE_X86), false, &lr); // exits
	return 0;
}

int main(void)
{
	void* probe = mmap((void*)0xffff0000u, 4096, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
	if (probe != (void*)0xffff0000u) {
		printf("SKIP: the top of the 32-bit address space is not free in this process\n");
		return SKIP_STATUS;
	}
	munmap(probe, 4096);

	check(in_child(whole_path, 0) == 0, "load, space and stack: image, zero-fill, commpage, guest-owned mappings, relocated strings, the guest elf_calls table");
	check(in_child(wrong_cputype, 0) == 1, "a 32-bit Mach-O that is not i386 is refused");
	check(in_child(occupied_segment, 0) == 1, "a segment address that is taken is not replaced (the loader exits)");
	return failures ? 1 : 0;
}
