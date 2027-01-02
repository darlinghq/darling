#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

// Host-side test of mldr's i386 path on a 64-bit host: the real 32-bit loader (loader.c) and stack builder (stack.c),
// with emu_space32_setup() and the guest allocator, on a small Mach-O image the test writes. Nothing is run: it checks
// what the guest would find, in memory below 4 GiB: the image where its segments say, the commpage at 0xffff0000, and the
// entry stack with copies of the argument and environment strings (the originals are on the host's stack, above 4 GiB).
// Each case runs in a child process, as the loader exits on a failed mapping.

#include <fcntl.h>
#include <sys/wait.h>
#include "emu/emu_bridge.h"
#include "emu/emu_guest_alloc32.h"
#include "emu/emu_stub32.h"
#include "i386_loader_stubs.h"

#define GEN_32BIT
#include "loader.c"
#include "stack.c"
#undef GEN_32BIT

#if defined(__x86_64__)
// An x86_64 host gives the guest the host's own x86 commpage (commpage.c).
#define PRIVATE
#include <i386/cpu_capabilities.h>
#define COMMPAGE_VERSION      _COMM_PAGE_THIS_VERSION
#define COMMPAGE_KERNEL_SHIFT (_COMM_PAGE_KERNEL_PAGE_SHIFT - _COMM_PAGE_START_ADDRESS)
#define COMMPAGE_USER_SHIFT   (_COMM_PAGE_USER_PAGE_SHIFT_32 - _COMM_PAGE_START_ADDRESS)
#else
// Another host gives an x86 guest the x86_64 layout, version 14, also for i386.
#define COMMPAGE_VERSION      14
#define COMMPAGE_KERNEL_SHIFT 0x4d
#define COMMPAGE_USER_SHIFT   0x4e
#endif

#define SKIP_STATUS 77
#define HEADER_ADDRESS 0x300000u
#define DATA_ADDRESS   0x400000u
#define DATA_ENTRY     0x400010u
#define UNIT           0x10000u // alignment that suits every host page size

// emu_elfcalls32.c copies the guest's stack arguments with this; nothing here calls an elf_calls entry.
int emu_copy_from_guest(void* dst, const void* guest, size_t len)
{
	memcpy(dst, guest, len);
	return 0;
}

int emu_copy_to_guest(void* guest, const void* src, size_t len)
{
	memcpy(guest, src, len);
	return 0;
}

void emu_elfcalls_fork_lock(void) {}
void emu_elfcalls_fork_unlock(bool is_child) { (void)is_child; }
void emu_signals_after_fork_child(void) {}
bool emu_elfcalls_has_pending_terminate(void) { return false; }
void emu_elfcalls_defer_terminate_fn(emu_thread_terminate_fn_t fn, void* s, unsigned long f, unsigned long p) { (void)fn; (void)s; (void)f; (void)p; }
uint32_t emu_invoke_guest_callback32(uint32_t fn, const uint32_t* a, size_t n) { (void)fn; (void)a; (void)n; return 0; }
uint32_t emu_dlsym32_wrap(void* sym, const char* name, char* err, size_t cap) { (void)sym; (void)name; (void)err; (void)cap; return 0; }
void emu_dlsym32_fork_lock(void) {}
void emu_dlsym32_fork_unlock(bool is_child) { (void)is_child; }
void emu_dlsym32_fork_reset(void) {}
void emu_hostlib32_fork_lock(void) {}
void emu_hostlib32_fork_unlock(bool is_child) { (void)is_child; }
int emu_hostlib32_guest_abi(void) { return 0; }
uint32_t emu_hostlib32_load32(const void* guest) { (void)guest; return 0; }
void emu_hostlib32_store32(void* guest, uint32_t value) { (void)guest; (void)value; }
uint32_t emu_hostlib32_invoke_guest(uint32_t fn, const uint32_t* args, size_t nargs) { (void)fn; (void)args; (void)nargs; return 0; }
void emu_lowheap32_fork_lock(void) { emu_guest32_fork_lock(); }
void emu_lowheap32_fork_unlock(bool is_child) { emu_guest32_fork_unlock(is_child); }
long emu_dlsym32_dispatch(uint32_t slot, struct emu_i386_state* state) { (void)slot; (void)state; return -ENOSYS; }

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

// How the image the next write_image() writes differs from a well-formed one; reset_variant() gives the defaults.
static struct {
	int32_t cputype;
	uint32_t unixthread_cmdsize, flavor, count;  // of LC_UNIXTHREAD
	uint32_t data_addr, data_size, data_cmdsize; // of the __DATA segment
	uint32_t sizeofcmds, ncmds;                  // 0: as written
	size_t file_size;                            // 0: whole
	const char* dylinker;                        // an LC_LOAD_DYLINKER naming this file, if set
	uint32_t dylinker_cmdsize, dylinker_offset;  // of that command (the name's offset in it)
	uint32_t uuid_cmdsize;                       // an LC_UUID of this size is added last, if set
	uint32_t first_cmdsize;                      // the first command's, if set (0 is a value: first_cmdsize_set)
	bool first_cmdsize_set;
} g_v;

static void reset_variant(void)
{
	memset(&g_v, 0, sizeof(g_v));
	g_v.cputype = CPU_TYPE_X86;
	g_v.unixthread_cmdsize = 80;
	g_v.flavor = 1;
	g_v.count = 16;
	g_v.data_addr = DATA_ADDRESS;
	g_v.data_size = 2 * UNIT;
	g_v.data_cmdsize = 56;
	g_v.dylinker_cmdsize = 32;
	g_v.dylinker_offset = 12;
}

// A Mach-O i386 executable: the header page (file offset 0) at HEADER_ADDRESS, a data segment at DATA_ADDRESS whose
// first bytes are "image!" and whose end is zero-fill (vmsize larger than the file part), and LC_UNIXTHREAD at DATA_ENTRY.
// g_v says how it is malformed, if it is.
static void write_image(const char* path)
{
	uint8_t image[3 * UNIT];
	memset(image, 0, sizeof(image));
	uint8_t* p = image;
	uint32_t* h = (uint32_t*)p;
	uint32_t ncmds = 3 + (g_v.dylinker != NULL) + (g_v.uuid_cmdsize != 0);
	uint32_t sizeofcmds = 2 * 56 + 80 + (g_v.dylinker ? g_v.dylinker_cmdsize : 0) + g_v.uuid_cmdsize;
	h[0] = MH_MAGIC;
	h[1] = (uint32_t)g_v.cputype;
	h[2] = 3;
	h[3] = MH_EXECUTE;
	h[4] = g_v.ncmds ? g_v.ncmds : ncmds;
	h[5] = g_v.sizeofcmds ? g_v.sizeofcmds : sizeofcmds;
	h[6] = 0;
	p += 28;
	const struct { const char* name; uint32_t vmaddr, vmsize, fileoff, filesize; int prot; uint32_t cmdsize; } segs[2] = {
		{ "__TEXT", HEADER_ADDRESS, UNIT, 0, UNIT, 1, 56 },
		{ "__DATA", g_v.data_addr, g_v.data_size, UNIT, 0x20, 3, g_v.data_cmdsize },
	};
	for (int i = 0; i < 2; i++) {
		put32(p, LC_SEGMENT);
		put32(p + 4, segs[i].cmdsize);
		strncpy((char*)p + 8, segs[i].name, 16);
		put32(p + 24, segs[i].vmaddr);
		put32(p + 28, segs[i].vmsize);
		put32(p + 32, segs[i].fileoff);
		put32(p + 36, segs[i].filesize);
		put32(p + 40, (uint32_t)segs[i].prot);
		put32(p + 44, (uint32_t)segs[i].prot);
		p += 56;
	}
	uint8_t* thread = p;
	put32(p, LC_UNIXTHREAD);
	put32(p + 4, g_v.unixthread_cmdsize);
	put32(p + 8, g_v.flavor);
	put32(p + 12, g_v.count);
	put32(p + 16 + 4 * 10, DATA_ENTRY); // eip
	p += 80;
	if (g_v.dylinker) {
		put32(p, LC_LOAD_DYLINKER);
		put32(p + 4, g_v.dylinker_cmdsize);
		put32(p + 8, g_v.dylinker_offset);
		strncpy((char*)p + 12, g_v.dylinker, 19);
		p += g_v.dylinker_cmdsize;
	}
	if (g_v.uuid_cmdsize) {
		put32(p, LC_UUID);
		put32(p + 4, g_v.uuid_cmdsize);
	}
	(void)thread;
	if (g_v.first_cmdsize_set)
		put32(image + 28 + 4, g_v.first_cmdsize);
	memcpy(image + UNIT, "image!", 7);
	memset(image + UNIT + 0x20, 0xaa, UNIT - 0x20); // file bytes past filesize: must not show through
	FILE* f = fopen(path, "wb");
	const size_t size = g_v.file_size ? g_v.file_size : sizeof(image);
	if (!f || fwrite(image, 1, size, f) != size || fclose(f) != 0)
		exit(3);
}

// A dynamic linker file that is only a header: enough to be refused, or not, by its cputype.
static void write_dylinker(const char* path, int32_t cputype)
{
	uint32_t h[7] = { MH_MAGIC, (uint32_t)cputype, 3, MH_DYLINKER, 0, 0, 0 };
	FILE* f = fopen(path, "wb");
	if (!f || fwrite(h, 1, sizeof(h), f) != sizeof(h) || fclose(f) != 0)
		exit(3);
}

static int open_image(const char* path)
{
	write_image(path);
	return open(path, O_RDONLY);
}

// Whether the mapping that holds `addr` has the permissions `want` (as /proc/self/maps writes them).
static bool perms_are(unsigned long addr, const char* want)
{
	FILE* f = fopen("/proc/self/maps", "r");
	char line[512];
	bool ok = false;
	while (f && fgets(line, sizeof(line), f)) {
		unsigned long lo, hi;
		char perms[8];
		if (sscanf(line, "%lx-%lx %7s", &lo, &hi, perms) == 3 && addr >= lo && addr < hi) {
			ok = strcmp(perms, want) == 0;
			break;
		}
	}
	if (f)
		fclose(f);
	return ok;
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

	reset_variant();
	int fd = open_image("image.macho");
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
	// the commpage of the x86 layout: its version, ncpus, the page shifts of the host
	if (*(const uint16_t*)(0xffff0000u + 0x1e) != COMMPAGE_VERSION || *(const uint8_t*)(0xffff0000u + 0x22) == 0)
		return 20;
	const uint8_t shift = (uint8_t)__builtin_ctzl((unsigned long)sysconf(_SC_PAGESIZE));
	if (*(const uint8_t*)(0xffff0000u + COMMPAGE_KERNEL_SHIFT) != shift ||
			*(const uint8_t*)(0xffff0000u + COMMPAGE_USER_SHIFT) != shift)
		return 21;
	// the page below the stack mapping is its guard: no access
	if (!perms_are(lr.stack_top - lr.stack_map_size - (unsigned long)sysconf(_SC_PAGESIZE), "---p"))
		return 22;
	if (!perms_are(lr.stack_top - lr.stack_map_size, "rw-p"))
		return 23;

	// mapped by the guest's allocator, so the guest owns the image and not the commpage
	struct emu_guest_space32* space = emu_guest32_default();
	if (emu_guest32_check_range(space, DATA_ADDRESS, UNIT) != 0)
		return 7;
	if (emu_guest32_check_range(space, 0xffff0000u, 4096) == 0)
		return 8;
	if (emu_guest32_munmap(space, DATA_ADDRESS, 2 * UNIT) != 0)
		return 9;
	if (emu_guest32_mmap(space, DATA_ADDRESS, UNIT, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) != DATA_ADDRESS)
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
	if ((argv[0] & 15) != 0) // the strings start on a 16-byte boundary
		return 24;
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
	for (unsigned i = 0; i < DARLING_EMU_ELFCALL_COUNT; i++) {
#if !DARLING_EMU_COMPAT32
		// under the other backends the guest's signal syscalls stay syscalls; this entry is NULL
		if (i == offsetof(struct elf_calls, linux_signal_syscall) / sizeof(void*)) {
			if (table[i] != 0)
				return 19;
			continue;
		}
#endif
		uint8_t expected[EMU_STUB32_SIZE];
		emu_write_stub32(expected, DARLING_EMU_ELFCALL_SYSCALL_BASE + i);
		if (table[i] == 0 || memcmp((const void*)(uintptr_t)table[i], expected, sizeof(expected)) != 0)
			return 19;
	}
	return 0;
}

// Runs fn in a child and returns its exit status (-1 if it was killed); what it wrote on stderr goes to text.
static int run_child(int (*fn)(uintptr_t), uintptr_t arg, char* text, size_t size)
{
	int pipefd[2];
	if (pipe(pipefd) != 0)
		return -1;
	fflush(stdout);
	pid_t pid = fork();
	if (pid == 0) {
		close(pipefd[0]);
		dup2(pipefd[1], 2);
		_exit(fn(arg));
	}
	close(pipefd[1]);
	size_t len = 0;
	ssize_t n;
	while (len < size - 1 && (n = read(pipefd[0], text + len, size - 1 - len)) > 0)
		len += (size_t)n;
	text[len] = 0;
	close(pipefd[0]);
	int status;
	waitpid(pid, &status, 0);
	return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

static int in_child(int (*fn)(uintptr_t), uintptr_t arg)
{
	char text[4096];
	return run_child(fn, arg, text, sizeof(text));
}

// The dynamic linker comes from dylinker_root: nothing under root_path has one.
static int inherited_root(uintptr_t unused)
{
	(void)unused;
	struct load_results lr = { .root_path = "noroot", .dylinker_root = "sysroot" };
	mkdir("sysroot", 0700);
	reset_variant();
	write_image("sysroot/dyld"); // an executable, so refused as a dynamic linker once it is opened
	g_v.dylinker = "/dyld";
	load32(open_image("image.macho"), false, &lr);
	return 0;
}

// Each malformed image must make the loader exit with status 1 (it reports on stderr): a crash is -1.
static int load_exits(uintptr_t unused)
{
	(void)unused;
	struct load_results lr;
	memset(&lr, 0, sizeof(lr));
	load32(open_image("image.macho"), false, &lr); // exits
	return 0;
}

// The loader exits with status 1 and says why on stderr: the message must be the one of the check that is meant to catch
// the image, so that a check that is removed is not hidden by another one.
static int refused(void (*variant)(void), const char* message)
{
	char text[4096];
	reset_variant();
	variant();
	return run_child(load_exits, 0, text, sizeof(text)) == 1 && strstr(text, message) != NULL;
}

static void v_wrong_cputype(void) { g_v.cputype = CPU_TYPE_ARM; }
static void v_thread_short(void) { g_v.unixthread_cmdsize = 56; }
static void v_thread_flavor(void) { g_v.flavor = 4; }
static void v_thread_count_low(void) { g_v.count = 8; }
static void v_thread_count_high(void) { g_v.count = 17; }
static void v_crosses_4g(void) { g_v.data_addr = 0xfffe0000u; g_v.data_size = 4 * UNIT; }
static void v_over_commpage(void) { g_v.data_addr = 0xfffe0000u; g_v.data_size = 2 * UNIT; }
static void v_dylinker_arm(void) { write_dylinker("dyld.arm", CPU_TYPE_ARM); g_v.dylinker = "dyld.arm"; }
static void v_dylinker_short(void) { g_v.dylinker = "dyld.arm"; g_v.dylinker_cmdsize = 8; }
static void v_dylinker_offset_low(void) { g_v.dylinker = "dyld.arm"; g_v.dylinker_offset = 4; }
static void v_dylinker_offset_high(void) { g_v.dylinker = "dyld.arm"; g_v.dylinker_offset = 64; }
static void v_uuid_short(void) { g_v.uuid_cmdsize = 16; }
static void v_truncated_header(void) { g_v.file_size = 10; }
static void v_sizeofcmds_past_file(void) { g_v.sizeofcmds = 0x100000; }
static void v_cmds_past_sizeofcmds(void) { g_v.ncmds = 100; }
static void v_cmdsize_zero(void) { g_v.ncmds = 1; g_v.sizeofcmds = 56; g_v.first_cmdsize = 0; g_v.first_cmdsize_set = true; }
static void v_cmdsize_unaligned(void) { g_v.ncmds = 1; g_v.sizeofcmds = 58; g_v.first_cmdsize = 58; g_v.first_cmdsize_set = true; }
static void v_cmdsize_past(void) { g_v.ncmds = 1; g_v.sizeofcmds = 56; g_v.first_cmdsize = 0x1000; g_v.first_cmdsize_set = true; }
static void v_segment_short(void) { g_v.data_cmdsize = 40; }
static void v_segment_past_file(void) { g_v.file_size = UNIT + 0x10; }

static int occupied_segment(uintptr_t unused)
{
	(void)unused;
	reset_variant();
	if (mmap((void*)DATA_ADDRESS, UNIT, PROT_READ, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) != (void*)DATA_ADDRESS)
		return 3;
	return load_exits(0);
}

// Argument strings that would fill most of the main stack are refused by setup_stack32, not written below the mapping.
static int huge_arguments(uintptr_t unused)
{
	(void)unused;
	reset_variant();
	struct load_results lr;
	memset(&lr, 0, sizeof(lr));
	load32(open_image("image.macho"), false, &lr);
	const size_t size = lr.stack_map_size / 2;
	char* big = malloc(size);
	memset(big, 'a', size - 1);
	big[size - 1] = 0;
	char* args[] = { big, NULL };
	char* env[] = { NULL };
	lr.argc = 1;
	lr.argv = args;
	lr.envc = 0;
	lr.envp = env;
	setup_stack32("/guest/prog", &lr); // exits
	return 0;
}

// A segment with no size is skipped, not an error.
static int empty_segment(uintptr_t unused)
{
	(void)unused;
	reset_variant();
	g_v.data_size = 0;
	struct load_results lr;
	memset(&lr, 0, sizeof(lr));
	load32(open_image("image.macho"), false, &lr);
	return lr.entry_point == DATA_ENTRY && lr.mh == HEADER_ADDRESS ? 0 : 1;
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
	check(refused(v_wrong_cputype, "Unsupported 32-bit Mach-O cputype"), "a 32-bit Mach-O that is not i386 is refused");
	check(in_child(occupied_segment, 0) == 1, "a segment address that is taken is not replaced (the loader exits)");
	check(refused(v_dylinker_arm, "Unsupported 32-bit Mach-O cputype"), "a dynamic linker that is not i386 is refused");
	check(refused(v_thread_short, "Truncated i386 LC_UNIXTHREAD"), "an LC_UNIXTHREAD shorter than the i386 thread state is refused");
	check(refused(v_thread_flavor, "Invalid i386 LC_UNIXTHREAD"), "an LC_UNIXTHREAD of another flavor is refused");
	check(refused(v_thread_count_low, "Invalid i386 LC_UNIXTHREAD"), "an LC_UNIXTHREAD with too few registers is refused");
	check(refused(v_thread_count_high, "Invalid i386 LC_UNIXTHREAD"), "an LC_UNIXTHREAD whose register count does not fit its command is refused");
	check(refused(v_crosses_4g, "past 4 GiB"), "a segment that reaches past 4 GiB is refused");
	check(refused(v_over_commpage, "Cannot mmap segment"), "a segment over the commpage is refused, the commpage kept");
	check(refused(v_dylinker_short, "is truncated"), "an LC_LOAD_DYLINKER too small to hold its name offset is refused");
	check(refused(v_dylinker_offset_low, "not inside its command"), "a dynamic linker name that starts inside the command header is refused");
	check(refused(v_dylinker_offset_high, "not inside its command"), "and one that starts past the command");
	check(refused(v_uuid_short, "is truncated"), "an LC_UUID too small to hold the 16 bytes is refused");
	check(refused(v_truncated_header, "Cannot read the mach header"), "a file shorter than a Mach header is refused");
	check(refused(v_sizeofcmds_past_file, "run past the end of the file"), "load commands that run past the end of the file are refused");
	check(refused(v_cmds_past_sizeofcmds, "is malformed"), "more commands than sizeofcmds holds are refused");
	check(refused(v_cmdsize_zero, "is malformed"), "a load command of size 0 is refused");
	check(refused(v_cmdsize_past, "is malformed"), "a load command that runs past the commands is refused");
	check(refused(v_cmdsize_unaligned, "is malformed"), "a load command whose size is not a multiple of 4 is refused");
	check(refused(v_segment_short, "is truncated"), "a segment command that is too small is refused");
	check(refused(v_segment_past_file, "past the end of the file"), "a segment whose file part is past the end of the file is refused");
	check(in_child(huge_arguments, 0) == 1, "argument strings that do not fit the main stack are refused");
	check(in_child(empty_segment, 0) == 0, "a segment with vmsize 0 is skipped, the image still loads");
	char why[4096];
	check(run_child(inherited_root, 0, why, sizeof(why)) == 1 && strstr(why, "unexpected Mach-O file type"),
		"the dynamic linker is loaded from dylinker_root");
	return failures ? 1 : 0;
}
