// Host-side test of mldr's commpage_setup(): the commpage is mapped at its
// fixed address without replacing anything already there (setup exits with
// status 1 instead), it is filled in, and it is read-only afterwards. The boot
// time in it is the host's (the btime of /proc/stat), in microseconds.
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <sched.h>
#include <setjmp.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include "commpage.h"

#define PRIVATE
#if defined(__aarch64__)
#include <arm/cpu_capabilities.h>
#else
#include <i386/cpu_capabilities.h>
#endif

#define SKIP_STATUS 77
#if defined(__aarch64__)
#define CPU_CLUSTERS_OFFSET 0x02F
#else
#define CPU_CLUSTERS_OFFSET 0x037
#endif

static int failures;

static void check(int ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failures++;
}

static const bool is64 = sizeof(void*) == 8;

static uintptr_t area_base(void)
{
	return (uintptr_t) commpage_address(is64);
}

static size_t area_length(void)
{
	return (size_t) commpage_length(is64);
}

static sigjmp_buf jb;

static void on_segv(int sig)
{
	(void) sig;
	siglongjmp(jb, 1);
}

// The permissions ("r--p") of the mapping that contains `addr`; "" if none does.
static void perms_at(uintptr_t addr, char* out)
{
	FILE* f = fopen("/proc/self/maps", "r");
	char line[512];

	out[0] = '\0';
	if (f == NULL)
		return;
	while (fgets(line, sizeof(line), f)) {
		unsigned long lo, hi;
		char p[8];
		if (sscanf(line, "%lx-%lx %7s", &lo, &hi, p) == 3 && addr >= lo && addr < hi) {
			strcpy(out, p);
			break;
		}
	}
	fclose(f);
}

static bool write_faults(volatile uint8_t* p)
{
	struct sigaction sa, old;
	bool faulted = false;

	memset(&sa, 0, sizeof(sa));
	sa.sa_handler = on_segv;
	sigaction(SIGSEGV, &sa, &old);
	if (sigsetjmp(jb, 1) == 0)
		*p = *p ^ 0xff;
	else
		faulted = true;
	sigaction(SIGSEGV, &old, NULL);
	return faulted;
}

// The btime of /proc/stat in microseconds; 0 if it cannot be read.
static uint64_t proc_btime_usec(void)
{
	FILE* f = fopen("/proc/stat", "r");
	char line[8192];
	unsigned long long seconds = 0;

	if (f == NULL)
		return 0;
	while (fgets(line, sizeof(line), f)) {
		if (sscanf(line, "btime %llu", &seconds) == 1)
			break;
	}
	fclose(f);
	return seconds * 1000000ULL;
}

// The commpage's boot time is the host's.
static bool boottime_matches(uint64_t boottime)
{
	const uint64_t expected = proc_btime_usec();
	return expected != 0 && boottime == expected;
}

// Runs fn in a child; returns its exit status, or -1 if it was killed.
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

// Something already occupies the page at `where` inside the commpage range.
// Exit status 1: setup refused (expected); 2: setup returned; 3: the
// scenario could not be set up.
static int occupied(uintptr_t where)
{
	uint8_t* mine = mmap((void*) where, 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
	if (mine != (uint8_t*) where)
		return 3;
	memset(mine, 0x5a, 4096);
	commpage_setup(is64);
	return 2;
}

// Exit status 0: filled in and read-only.
static int protections(uintptr_t unused)
{
	(void) unused;
	char p[8];
	uintptr_t base = area_base();
	size_t length = area_length();

	commpage_setup(is64);

	if (strcmp((const char*) base, is64 ? "commpage 64-bit" : "commpage 32-bit") != 0)
		return 10;
	if (*(volatile uint16_t*) _COMM_PAGE_VERSION != _COMM_PAGE_THIS_VERSION)
		return 11;
	// the CPU count: a field of the capabilities, which the byte at _COMM_PAGE_NCPUS is part of
	if ((*(volatile uint32_t*) _COMM_PAGE_CPU_CAPABILITIES & kNumCPUs) == 0 || *(volatile uint8_t*) _COMM_PAGE_NCPUS == 0)
		return 15;
	const long configured = sysconf(_SC_NPROCESSORS_CONF);
	const uint8_t expected = configured > UINT8_MAX ? UINT8_MAX : configured;
	if (*(volatile uint8_t*) _COMM_PAGE_NCPUS != expected || *(volatile uint8_t*) _COMM_PAGE_PHYSICAL_CPUS != expected ||
			*(volatile uint8_t*) _COMM_PAGE_LOGICAL_CPUS != expected)
		return 17;
	if (!boottime_matches(*(volatile uint64_t*) _COMM_PAGE_BOOTTIME_USEC))
		return 18;

	// _COMM_PAGE_CPU_CLUSTERS, which i386 headers before xnu 12377 do not name
	if (*(volatile uint8_t*)(base + CPU_CLUSTERS_OFFSET) != 1)
		return 16;

	perms_at(base, p);
	if (strcmp(p, "r--p") != 0)
		return 12;
	perms_at(base + length - 1, p);
	if (strcmp(p, "r--p") != 0)
		return 13;
	if (!write_faults((volatile uint8_t*) base))
		return 14;
	return 0;
}

static int restrict_to_one_cpu(uintptr_t is64)
{
	cpu_set_t allowed;
	if (sched_getaffinity(0, sizeof(allowed), &allowed) != 0)
		return SKIP_STATUS;

	int cpu;
	for (cpu = 0; cpu < CPU_SETSIZE && !CPU_ISSET(cpu, &allowed); ++cpu)
		;
	if (cpu == CPU_SETSIZE)
		return SKIP_STATUS;

	CPU_ZERO(&allowed);
	CPU_SET(cpu, &allowed);
	if (sched_setaffinity(0, sizeof(allowed), &allowed) != 0)
		return SKIP_STATUS;

	commpage_setup(is64);
	uintptr_t base = commpage_address(is64);
	uintptr_t offset = _COMM_PAGE_ACTIVE_CPUS - _COMM_PAGE_START_ADDRESS;
	return *(const uint8_t*)(base + offset) == 1 ? 0 : 1;
}

// x86 guests of the emulator backend on a host of another architecture (commpage.c).
#if (DARLING_EMU_GUEST_X86_64 || DARLING_EMU_GUEST_I386) && !defined(__x86_64__)
#define TEST_EMU_X86_GUEST 1
#else
#define TEST_EMU_X86_GUEST 0
#endif

#if TEST_EMU_X86_GUEST
// The commpage of an emulated x86 guest: x86_64 when is64, i386 otherwise.
static int protections_x86_guest(uintptr_t is64)
{
	char p[8];
	uintptr_t base = commpage_address_arch(is64, true);
	size_t length = commpage_length_arch(is64, true);

	if (base != (is64 ? 0x00007fffffe00000ULL : 0xffff0000UL) || length != 4096)
		return 20;

	commpage_setup_arch(is64, true);

	if (strcmp((const char*) base, is64 ? "commpage 64-bit" : "commpage 32-bit") != 0)
		return 21;
	if (*(volatile uint16_t*)(base + 0x01E) != 14)
		return 22;
	uint64_t caps64 = *(volatile uint64_t*)(base + 0x010);
	if ((caps64 & 0x4000000000000000ULL) == 0 || (caps64 & 0x00000200ULL) == 0)
		return 23;
	uint8_t expected_shift = (uint8_t)__builtin_ctzl(sysconf(_SC_PAGESIZE));
	if (*(volatile uint8_t*)(base + 0x04D) != expected_shift ||
	    *(volatile uint8_t*)(base + 0x04E) != expected_shift)
		return 24;
	if (*(volatile uint8_t*)(base + 0x022) == 0)
		return 27;
	if (!boottime_matches(*(volatile uint64_t*)(base + 0x0C8)))
		return 28;
	if (*(volatile uint8_t*)(base + 0x037) != 1)
		return 29;

	perms_at(base, p);
	if (strcmp(p, "r--p") != 0)
		return 25;
	if (!write_faults((volatile uint8_t*) base))
		return 26;
	return 0;
}
#endif

int main(void)
{
	uintptr_t base = area_base();
	size_t length = area_length();

	// The process may find its own stack in the range; mldr then executes
	// itself again (ensure_top_range_free()). Nothing to test then.
	void* probe = mmap((void*) base, length, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
	if (probe != (void*) base) {
		printf("SKIP: the commpage range is not free in this process\n");
		return SKIP_STATUS;
	}
	munmap(probe, length);

	int affinity = in_child(restrict_to_one_cpu, is64);
	if (affinity == SKIP_STATUS)
		printf("SKIP: execution affinity cannot be changed in this process\n");
	else
		check(affinity == 0, "active CPUs reflects a single-CPU affinity mask");
#if defined(__x86_64__)
	if (affinity != SKIP_STATUS)
		check(in_child(restrict_to_one_cpu, false) == 0, "i386 commpage reports one active CPU");
#endif

	check(commpage_cpu_count(256) == 255 && commpage_cpu_count(4096) == 255 && commpage_cpu_count(255) == 255
		&& commpage_cpu_count(1) == 1 && commpage_cpu_count(0) == 1 && commpage_cpu_count(-1) == 1,
		"a CPU count stays within its byte");
	check(in_child(protections, 0) == 0, "free range: filled in (incl. the host boot time), every page r--p, writes fault");
	check(in_child(occupied, base) == 1, "a mapping at the start of the range is not replaced");
	check(in_child(occupied, base + length - 4096) == 1, "a mapping at the end of the range is not replaced");
#if TEST_EMU_X86_GUEST && DARLING_EMU_GUEST_X86_64
	check(in_child(protections_x86_guest, 1) == 0,
		"x86_64 guest commpage: mapped at 0x7fffffe00000, version 14, kIsTranslated, boot time at 0xc8, r--p");
#endif
#if TEST_EMU_X86_GUEST && DARLING_EMU_GUEST_I386
	check(in_child(protections_x86_guest, 0) == 0,
		"i386 guest commpage: mapped at 0xffff0000, signature 32-bit, the same x86 offsets (version 14, page shifts at 0x4d and 0x4e), r--p");
#endif

	return failures ? 1 : 0;
}
