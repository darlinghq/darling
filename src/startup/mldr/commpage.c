#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "commpage.h"
#include <sys/mman.h>
#include <sched.h>
#include <stdio.h>
#include <errno.h>
#include <tgmath.h>
#include <string.h>
#include <stdlib.h>
#if defined(__x86_64__)
#include "cpu_caps_x86.h"
#endif
#include <unistd.h>
#include <time.h>
#include <sys/sysinfo.h>
#if defined(__aarch64__)
#include <sys/auxv.h>
#include <asm/hwcap.h>
#endif

// Include commpage definitions
#define PRIVATE
#if defined(__aarch64__)
#include <arm/cpu_capabilities.h>
#else
#include <i386/cpu_capabilities.h>
#endif
#include <darling/commpage_caps.h>
#include "host_address.h"

static const char* SIGNATURE32 = "commpage 32-bit";
static const char* SIGNATURE64 = "commpage 64-bit";

// x86 guests run by the emulator backend (emu/) on a host of another architecture get the x86 commpage.
#if (DARLING_EMU_GUEST_X86_64 || DARLING_EMU_GUEST_I386) && !defined(__x86_64__)
#define MLDR_EMU_X86_GUEST 1
#else
#define MLDR_EMU_X86_GUEST 0
#endif

#if MLDR_EMU_X86_GUEST
#define X86_64_COMM_PAGE_BASE_ADDRESS      0x00007fffffe00000ULL
// An i386 process on the same x86 layout: the same offsets and version, at the 32-bit commpage address.
#define X86_32_COMM_PAGE_BASE_ADDRESS      0xffff0000UL
#define X86_64_COMM_PAGE_AREA_LENGTH       4096UL
#define X86_64_COMM_PAGE_THIS_VERSION      14
#define X86_64_COMM_PAGE_KER_PAGE_SHIFT    0x04D
#define X86_64_COMM_PAGE_USR_PAGE_SHIFT_64 0x04E
#define X86_64_COMM_PAGE_BOOTTIME_USEC     0x0C8
#define X86_64_CAP_MMX                     0x00000001ULL
#define X86_64_CAP_SSE                     0x00000002ULL
#define X86_64_CAP_SSE2                    0x00000004ULL
#define X86_64_CAP_SSE3                    0x00000008ULL
#define X86_64_CAP_CACHE64                 0x00000020ULL
#define X86_64_CAP_FAST_TLS                0x00000080ULL
#define X86_64_CAP_SSSE3                   0x00000100ULL
#define X86_64_CAP_64BIT                   0x00000200ULL
#define X86_64_CAP_SSE4_1                  0x00000400ULL
#define X86_64_CAP_SSE4_2                  0x00000800ULL
#define X86_64_CAP_IS_TRANSLATED           0x4000000000000000ULL
#endif

static uint64_t get_cpu_caps(void);

uint8_t commpage_cpu_count(long count)
{
	if (count <= 0)
		return 1;
	return count > UINT8_MAX ? UINT8_MAX : (uint8_t) count;
}

uint8_t commpage_active_cpu_count(void)
{
	cpu_set_t allowed;
	long count = 0;
	if (sched_getaffinity(0, sizeof(allowed), &allowed) == 0)
		count = CPU_COUNT(&allowed);
	if (count <= 0)
		count = sysconf(_SC_NPROCESSORS_ONLN);
	return commpage_cpu_count(count);
}

#define CGET(p) (commpage + ((p)-_COMM_PAGE_START_ADDRESS))

void commpage_setup(bool _64bit)
{
	commpage_setup_arch(_64bit, false);
}

void commpage_setup_arch(bool _64bit, bool emulated_x86)
{
	uint8_t* commpage;
	uint64_t* cpu_caps64;
	uint32_t* cpu_caps;
	uint16_t* version;
	uint16_t* cache_linesize;
	char* signature;
	uint64_t my_caps;
	uint8_t *ncpus, *nactivecpus;
	uint8_t *physcpus, *logcpus;
	uint8_t *user_page_shift, *kernel_page_shift;
	struct sysinfo si;
	void* base = (void*)commpage_address_arch(_64bit, emulated_x86);
	size_t length = commpage_length_arch(_64bit, emulated_x86);

	commpage = (uint8_t*) mmap(base, length, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE, -1, 0);
	// Kernels before 4.17 ignore MAP_FIXED_NOREPLACE and treat the address as a hint.
	if (commpage != MAP_FAILED && commpage != base)
	{
		munmap(commpage, length);
		commpage = MAP_FAILED;
		errno = EEXIST;
	}
	if (commpage == MAP_FAILED)
	{
#if MLDR_EMU_X86_GUEST
		if (emulated_x86 && _64bit && (errno == ENOMEM || errno == EINVAL))
		{
			// the x86_64 commpage sits at the top of a 47-bit user address space, which the host kernel must offer
			fprintf(stderr, "Cannot mmap x86_64 commpage at %p: %s (the host kernel needs a user address space of at "
				"least 47 bits%s)\n", base, strerror(errno),
#if defined(__aarch64__)
				": CONFIG_ARM64_VA_BITS_48=y"
#else
				""
#endif
				);
			exit(1);
		}
#endif
		fprintf(stderr, "Cannot mmap commpage: %s\n", strerror(errno));
		exit(1);
	}

	signature = (char*)CGET(_COMM_PAGE_SIGNATURE);
	version = (uint16_t*)CGET(_COMM_PAGE_VERSION);
	cpu_caps64 = (uint64_t*)CGET(_COMM_PAGE_CPU_CAPABILITIES64);
   	cpu_caps = (uint32_t*)CGET(_COMM_PAGE_CPU_CAPABILITIES);

	strcpy(signature, _64bit ? SIGNATURE64 : SIGNATURE32);
#if MLDR_EMU_X86_GUEST
	*version = emulated_x86 ? X86_64_COMM_PAGE_THIS_VERSION : _COMM_PAGE_THIS_VERSION;
#else
	*version = _COMM_PAGE_THIS_VERSION;
#endif

	ncpus = (uint8_t*)CGET(_COMM_PAGE_NCPUS);
	*ncpus = commpage_cpu_count(sysconf(_SC_NPROCESSORS_CONF));

	nactivecpus = (uint8_t*)CGET(_COMM_PAGE_ACTIVE_CPUS);
	*nactivecpus = commpage_active_cpu_count();

	// Better imprecise information than no information
	physcpus = (uint8_t*)CGET(_COMM_PAGE_PHYSICAL_CPUS);
	logcpus = (uint8_t*)CGET(_COMM_PAGE_LOGICAL_CPUS);
	*physcpus = *logcpus = *ncpus;

	// Code that aligns buffers to the cache line reads its size from here rather than
	// from sysctl; leaving it zero makes such sizes zero. Keep it equal to the
	// hw.cachelinesize the kernel emulation reports.
	cache_linesize = (uint16_t*)CGET(_COMM_PAGE_CACHE_LINESIZE);
	*cache_linesize = 64;

	// I'm not sure if Linux has separate page sizes for kernel and user space.
	// Apple's code uses left shift logical (1 << user_page_shift) to get the page size value.
	// Since it's very unlikely that the page size won't be a power of 2, we can use __builtin_ctzl()
	// as a substitute for log2().
#if MLDR_EMU_X86_GUEST
	if (emulated_x86)
	{
		kernel_page_shift = (uint8_t*)(commpage + X86_64_COMM_PAGE_KER_PAGE_SHIFT);
		user_page_shift = (uint8_t*)(commpage + X86_64_COMM_PAGE_USR_PAGE_SHIFT_64);
	}
	else
#endif
	{
		user_page_shift = (uint8_t*)CGET(_64bit ? _COMM_PAGE_USER_PAGE_SHIFT_64 : _COMM_PAGE_USER_PAGE_SHIFT_32);
		kernel_page_shift = (uint8_t*)CGET(_COMM_PAGE_KERNEL_PAGE_SHIFT);
	}
	*kernel_page_shift = *user_page_shift = (uint8_t)__builtin_ctzl(sysconf(_SC_PAGESIZE));

#if MLDR_EMU_X86_GUEST
	if (emulated_x86)
	{
		my_caps = X86_64_CAP_MMX | X86_64_CAP_SSE | X86_64_CAP_SSE2 | X86_64_CAP_SSE3 |
			X86_64_CAP_CACHE64 | X86_64_CAP_FAST_TLS | X86_64_CAP_SSSE3 |
			X86_64_CAP_64BIT | X86_64_CAP_SSE4_1 | X86_64_CAP_SSE4_2 |
			X86_64_CAP_IS_TRANSLATED | ((uint64_t)(*ncpus) << kNumCPUsShift);
	}
	else
#endif
	{
		my_caps = get_cpu_caps();
		// the cache line size bit: libraries such as vImage align row sizes to twice the line size read from here,
		// and with no bit set every aligned size comes out 0. x86-64 lines are 64 bytes.
		my_caps |= kCache64;
		// The CPU count is a field of the capabilities (_NumCPUs() reads it there), and the byte
		// _COMM_PAGE_NCPUS names is part of that word, so the word must carry it.
		my_caps |= ((uint64_t)(*ncpus) << kNumCPUsShift) & kNumCPUs;
	}
	if (*ncpus == 1)
		my_caps |= kUP;

#if DARLING_EMU_GUEST_PPC && defined(__x86_64__)
	// the PowerPC programs this mldr runs: arch(1), Launch Services and posix_spawn ask the commpage
	my_caps |= DARLING_COMMPAGE_CAP_PPC_GUEST;
#endif
#if DARLING_EMU_GUEST_ARM64 && defined(__x86_64__)
	my_caps |= DARLING_COMMPAGE_CAP_ARM64_GUEST;
#endif
	*cpu_caps = (uint32_t) my_caps;
	*cpu_caps64 = my_caps;

#if defined(__aarch64__)
	// what Launch Services may open: the programs of other architectures this mldr can run
	if (_64bit && !emulated_x86)
	{
		uint8_t guests = 0;
#if DARLING_EMU_GUEST_X86_64
		if (!host_has_address(X86_64_COMM_PAGE_BASE_ADDRESS))
			guests |= DARLING_COMMPAGE_ARM64_NO_X86_64 | DARLING_COMMPAGE_ARM64_SMALL_ADDRESS_SPACE;
#else
		guests |= DARLING_COMMPAGE_ARM64_NO_X86_64;
#endif
#if !DARLING_EMU_GUEST_I386
		guests |= DARLING_COMMPAGE_ARM64_NO_I386;
#endif
#if DARLING_EMU_GUEST_PPC
		guests |= DARLING_COMMPAGE_ARM64_PPC_GUEST;
#endif
		commpage[DARLING_COMMPAGE_ARM64_GUESTS_OFFSET] = guests;
	}
#endif

	if (sysinfo(&si) == 0)
	{
		uint64_t* memsize = (uint64_t*)CGET(_COMM_PAGE_MEMORY_SIZE);
		*memsize = si.totalram * si.mem_unit;
	}

	const uint64_t boottime = commpage_boottime_usec();
#if MLDR_EMU_X86_GUEST
	if (emulated_x86)
		memcpy(commpage + X86_64_COMM_PAGE_BOOTTIME_USEC, &boottime, sizeof(boottime));
	else
#endif
		memcpy(CGET(_COMM_PAGE_BOOTTIME_USEC), &boottime, sizeof(boottime));

	// The commpage is only written here and, for a new boot time, by the
	// kernel side of libsystem_kernel (boottime.c); guest code only reads it.
	// Darling puts no routines in the text part of the area, so none of it is
	// executable.
	if (mprotect(commpage, length, PROT_READ) != 0)
	{
		fprintf(stderr, "Cannot protect commpage: %s\n", strerror(errno));
		exit(1);
	}
}

// The host's boot time: the btime of /proc/stat, which is the whole seconds of CLOCK_REALTIME - CLOCK_BOOTTIME.
static unsigned long proc_stat_btime(void)
{
	FILE* f = fopen("/proc/stat", "r");
	char line[256];
	unsigned long seconds = 0;

	if (f == NULL)
		return 0;
	while (fgets(line, sizeof(line), f))
	{
		if (strncmp(line, "btime ", 6) == 0)
		{
			seconds = strtoul(line + 6, NULL, 10);
			break;
		}
		// skip the rest of a line longer than the buffer (the intr line)
		while (strchr(line, '\n') == NULL && fgets(line, sizeof(line), f))
			;
	}
	fclose(f);
	return seconds;
}

uint64_t commpage_boottime_usec(void)
{
	struct timespec real, boot;

	// btime as the host kernel computes it, without reading /proc/stat (which formats every interrupt count) unless
	// the offset is too close to a whole second to tell which second btime is in.
	if (clock_gettime(CLOCK_REALTIME, &real) == 0 && clock_gettime(CLOCK_BOOTTIME, &boot) == 0)
	{
		const long long offset = (long long)(real.tv_sec - boot.tv_sec) * 1000000000LL + (real.tv_nsec - boot.tv_nsec);
		const long long fraction = offset % 1000000000LL;
		if (offset > 0 && fraction > 2000000LL && fraction < 1000000000LL - 2000000LL)
			return (uint64_t)(offset / 1000000000LL) * 1000000ULL;
	}
	return (uint64_t)proc_stat_btime() * 1000000ULL;
}

uint64_t get_cpu_caps(void)
{
	uint64_t caps = 0;

#if defined(__aarch64__)
	unsigned long hwcap = getauxval(AT_HWCAP);

	// NEON/Advanced SIMD is always present on ARM64
	caps |= kHasNeon;
	caps |= kHasVfp;
	caps |= kHasFMA;

	if (hwcap & HWCAP_FP)
		caps |= kHasVfp;
	if (hwcap & HWCAP_FPHP)
		caps |= kHasNeonFP16;
	if (hwcap & HWCAP_ASIMDHP)
		caps |= kHasNeonHPFP;
	if (hwcap & HWCAP_ATOMICS)
		caps |= kHasARMv81Atomics;
	if (hwcap & HWCAP_CRC32)
		caps |= kHasARMv8Crc32;
	if (hwcap & HWCAP_AES)
		caps |= kHasARMv8Crypto;
	if (hwcap & HWCAP_SHA2)
		caps |= kHasARMv8Crypto;
#ifdef HWCAP_SHA512
	if (hwcap & HWCAP_SHA512)
		caps |= kHasARMv82SHA512;
#endif
#ifdef HWCAP_SHA3
	if (hwcap & HWCAP_SHA3)
		caps |= kHasARMv82SHA3;
#endif
	if (hwcap & HWCAP_EVTSTRM)
		caps |= kHasEvent;

#else /* x86 */
	{
		struct x86_cpu_features features;

		x86_cpu_features_read(&features);
		caps = x86_cpu_caps_decode(&features);
	}
#endif /* __aarch64__ */

	return caps;
}

unsigned long commpage_address(bool _64bit)
{
	return commpage_address_arch(_64bit, false);
}

unsigned long commpage_address_arch(bool _64bit, bool emulated_x86)
{
#if MLDR_EMU_X86_GUEST
	if (emulated_x86)
		return _64bit ? X86_64_COMM_PAGE_BASE_ADDRESS : X86_32_COMM_PAGE_BASE_ADDRESS;
#else
	(void)emulated_x86;
#endif
	return _64bit ? _COMM_PAGE64_BASE_ADDRESS : _COMM_PAGE32_BASE_ADDRESS;
}

unsigned long commpage_length(bool _64bit)
{
	return commpage_length_arch(_64bit, false);
}

unsigned long commpage_length_arch(bool _64bit, bool emulated_x86)
{
#if MLDR_EMU_X86_GUEST
	if (emulated_x86)
		return X86_64_COMM_PAGE_AREA_LENGTH;
#else
	(void)emulated_x86;
#endif
	return _64bit ? _COMM_PAGE64_AREA_LENGTH : _COMM_PAGE32_AREA_LENGTH;
}

