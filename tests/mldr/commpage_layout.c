// Host-side check that mldr's commpage writers fill the fields where, and with the bits that, a guest built with
// xnu's headers reads them. guest_layout.h holds the constants run-commpage-layout-test.sh takes from those headers.
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/sysinfo.h>
#include <sys/wait.h>
#if defined(__aarch64__)
#include <sys/auxv.h>
#include <asm/hwcap.h>
#else
#include "cpu_caps_x86.h"
#endif
#include "commpage.h"
#include "guest_layout.h"

// emu_arm64.c's writer, which run-commpage-layout-test.sh extracts: the file itself needs dynarmic
uintptr_t emu_arm64_setup_commpage(void);

static int failures;

static void check(bool ok, const char* arch, const char* what)
{
	printf("%s: %s: %s\n", ok ? "PASS" : "FAIL", arch, what);
	if (!ok)
		failures++;
}

struct layout {
	const char* arch;
	uint64_t base, this_version;
	uint64_t version, caps64, caps32, ncpus, active, physical, logical, clusters, cpu_to_cluster, memory, line_size,
		boottime, kernel_shift, user_shift, cache64, up, cpus_shift;
};

#define LAYOUT(arch, A, user) { arch, G_##A##_BASE, G_##A##_THIS_VERSION, G_##A##_VERSION, G_##A##_CPU_CAPABILITIES64, \
	G_##A##_CPU_CAPABILITIES, G_##A##_NCPUS, G_##A##_ACTIVE_CPUS, G_##A##_PHYSICAL_CPUS, G_##A##_LOGICAL_CPUS, \
	G_##A##_CPU_CLUSTERS, G_##A##_CPU_TO_CLUSTER, G_##A##_MEMORY_SIZE, G_##A##_CACHE_LINESIZE, \
	G_##A##_BOOTTIME_USEC, G_##A##_KERNEL_PAGE_SHIFT, G_##A##_##user, G_##A##_CAP_CACHE64, G_##A##_CAP_UP, G_##A##_CPUS_SHIFT }

// Fills the page as mldr does and returns the guest's view of the CPU's features, 0 if the layout cannot be read.
static uint64_t fill(const struct layout* l, bool is64, bool emulated_x86)
{
	const uint64_t offsets[] = { l->version, l->caps64, l->caps32, l->ncpus, l->active, l->physical, l->logical,
		l->clusters, l->cpu_to_cluster + 255, l->memory, l->line_size, l->boottime, l->kernel_shift,
		l->user_shift };
	for (size_t i = 0; i < sizeof(offsets) / sizeof(offsets[0]); i++) {
		if (offsets[i] >= 4096) {
			check(false, l->arch, "every field is in the one page mldr maps");
			return 0;
		}
	}
	check(commpage_address_arch(is64, emulated_x86) == l->base, l->arch, "the page is where the guest looks for it");
	commpage_setup_arch(is64, emulated_x86);

	const uint8_t* page = (const uint8_t*)(uintptr_t) l->base;
	const uint8_t shift = (uint8_t) __builtin_ctzl(sysconf(_SC_PAGESIZE));
	uint16_t version, line;
	uint32_t caps32;
	uint64_t caps64, memory, boottime;
	memcpy(&version, page + l->version, sizeof(version));
	memcpy(&line, page + l->line_size, sizeof(line));
	memcpy(&boottime, page + l->boottime, sizeof(boottime));
	memcpy(&caps32, page + l->caps32, sizeof(caps32));
	memcpy(&caps64, page + l->caps64, sizeof(caps64));
	memcpy(&memory, page + l->memory, sizeof(memory));

	check(version == l->this_version, l->arch, "version");
	check(caps32 == (uint32_t) caps64, l->arch, "both capability words agree");
	check(caps64 & l->cache64, l->arch, "64-byte cache lines");
	const long configured = sysconf(_SC_NPROCESSORS_CONF);
	const uint8_t cpus = configured > UINT8_MAX ? UINT8_MAX : configured;
	// _NumCPUs() reads the count from the capabilities, the byte at _COMM_PAGE_NCPUS
	check(page[l->ncpus] == cpus && (uint8_t)(caps64 >> l->cpus_shift) == cpus, l->arch, "number of CPUs");
	check(!(caps64 & l->up) == (cpus != 1), l->arch, "single CPU bit");
	check(page[l->active] && page[l->active] <= cpus, l->arch, "active CPUs");
	check(page[l->physical] == cpus && page[l->logical] == cpus, l->arch, "physical and logical CPUs");
	check(page[l->clusters] == 1, l->arch, "one CPU cluster");
	static const uint8_t zero[256];
	check(memcmp(page + l->cpu_to_cluster, zero, sizeof(zero)) == 0, l->arch, "every CPU is in cluster 0");
	struct sysinfo si;
	check(sysinfo(&si) == 0 && memory == (uint64_t) si.totalram * si.mem_unit, l->arch, "memory size");
	check(line == 64, l->arch, "cache line size");
	check(boottime != 0 && boottime == commpage_boottime_usec(), l->arch, "boot time");
	check(page[l->kernel_shift] == shift && page[l->user_shift] == shift, l->arch, "page shifts");
	return caps64 & ~(l->cache64 | l->up | (0xFFULL << l->cpus_shift));
}

// The page an emulated arm64 guest gets on any host: the host's CPU counts, 16 KiB pages. Returns the failure count.
static int check_emulated_arm64(void)
{
	const char* arch = "arm64 (emulator writer)";
	failures = 0;
	check(emu_arm64_setup_commpage() == G_ARM64_BASE, arch, "the page is where the guest looks for it");

	const uint8_t* page = (const uint8_t*)(uintptr_t) G_ARM64_BASE;
	uint16_t version, line;
	uint32_t caps32;
	uint64_t caps64, memory, boottime;
	memcpy(&version, page + G_ARM64_VERSION, sizeof(version));
	memcpy(&line, page + G_ARM64_CACHE_LINESIZE, sizeof(line));
	memcpy(&caps32, page + G_ARM64_CPU_CAPABILITIES, sizeof(caps32));
	memcpy(&caps64, page + G_ARM64_CPU_CAPABILITIES64, sizeof(caps64));
	memcpy(&memory, page + G_ARM64_MEMORY_SIZE, sizeof(memory));
	memcpy(&boottime, page + G_ARM64_BOOTTIME_USEC, sizeof(boottime));

	const uint8_t cpus = commpage_cpu_count(sysconf(_SC_NPROCESSORS_CONF));
	check(version == G_ARM64_THIS_VERSION, arch, "version");
	check(caps32 == (uint32_t) caps64, arch, "both capability words agree");
	// what the translator implements and the CPU count, no feature taken from the host
	check(caps64 == (G_ARM64_CAP_NEON | G_ARM64_CAP_VFP | G_ARM64_CAP_FMA | G_ARM64_CAP_CRYPTO | G_ARM64_CAP_LSE
		| G_ARM64_CAP_CRC32 | G_ARM64_CAP_CACHE64 | (cpus == 1 ? G_ARM64_CAP_UP : 0)
		| ((uint64_t) cpus << G_ARM64_CPUS_SHIFT)), arch, "capabilities");
	check(page[G_ARM64_NCPUS] == cpus, arch, "number of CPUs");
	check(page[G_ARM64_ACTIVE_CPUS] == commpage_active_cpu_count() && page[G_ARM64_PHYSICAL_CPUS] == cpus
		&& page[G_ARM64_LOGICAL_CPUS] == cpus, arch, "CPU counts");
	check(page[G_ARM64_CPU_CLUSTERS] == 1, arch, "one CPU cluster");
	static const uint8_t zero[256];
	check(memcmp(page + G_ARM64_CPU_TO_CLUSTER, zero, sizeof(zero)) == 0, arch, "every CPU is in cluster 0");
	check(memory != 0, arch, "memory size");
	check(line == 64, arch, "cache line size");
	check(page[G_ARM64_USER_TIMEBASE] == G_ARM64_TIMEBASE_SPEC, arch, "user timebase");
	check(boottime != 0 && boottime == commpage_boottime_usec(), arch, "boot time");
	check(page[G_ARM64_KERNEL_PAGE_SHIFT] == 14 && page[G_ARM64_USER_PAGE_SHIFT_64] == 14, arch, "page shifts");
	return failures;
}

int main(void)
{
	// in a child: both arm64 writers map the same address
	const pid_t pid = fork();
	if (pid == 0) {
		const int failed = check_emulated_arm64();
		fflush(stdout);
		_exit(failed ? 1 : 0);
	}
	int status = 0;
	if (pid < 0 || waitpid(pid, &status, 0) != pid || !WIFEXITED(status) || WEXITSTATUS(status) != 0)
		failures++;

#if defined(__aarch64__)
	const struct layout arm64 = LAYOUT("arm64", ARM64, USER_PAGE_SHIFT_64);
	const uint64_t caps = fill(&arm64, true, false);
	const unsigned long hwcap = getauxval(AT_HWCAP);
	const struct { uint64_t cap; unsigned long host; const char* name; } bits[] = {
		{ G_ARM64_CAP_EVENT, HWCAP_EVTSTRM, "event stream" },
		{ G_ARM64_CAP_FP16, HWCAP_FPHP, "FP16" },
		{ G_ARM64_CAP_HPFP, HWCAP_ASIMDHP, "AdvSIMD half precision" },
		{ G_ARM64_CAP_LSE, HWCAP_ATOMICS, "LSE" },
		{ G_ARM64_CAP_CRC32, HWCAP_CRC32, "CRC32" },
		{ G_ARM64_CAP_CRYPTO, HWCAP_AES | HWCAP_SHA2, "AES and SHA2" },
		{ G_ARM64_CAP_SHA512, HWCAP_SHA512, "SHA512" },
		{ G_ARM64_CAP_SHA3, HWCAP_SHA3, "SHA3" },
		{ G_ARM64_CAP_DIT, HWCAP_DIT, "DIT" },
		{ G_ARM64_CAP_SB, HWCAP_SB, "SB" },
	};
	uint64_t known = G_ARM64_CAP_NEON | G_ARM64_CAP_VFP | G_ARM64_CAP_FMA;
	check((caps & known) == known, arm64.arch, "AdvSIMD, VFP and FMA");
	for (size_t i = 0; i < sizeof(bits) / sizeof(bits[0]); i++) {
		known |= bits[i].cap;
		check(!(caps & bits[i].cap) == !(hwcap & bits[i].host), "arm64 capability follows the host", bits[i].name);
	}
	check((caps & ~known) == 0, arm64.arch, "no other capability");

	const struct layout x86_64 = LAYOUT("x86_64 (emulated)", X86_64, USER_PAGE_SHIFT_64);
	const uint64_t translated = G_X86_64_CAP_SSE4_2_AND_OLDER | G_X86_64_CAP_FAST_TLS | G_X86_64_CAP_64BIT
		| G_X86_64_CAP_TRANSLATED;
	check(fill(&x86_64, true, true) == translated, x86_64.arch, "capabilities");
	const struct layout i386 = LAYOUT("i386 (emulated)", I386, USER_PAGE_SHIFT_32);
	check(fill(&i386, false, true) == translated, i386.arch, "capabilities");
#else
	struct x86_cpu_features features;
	x86_cpu_features_read(&features);
	const uint64_t host = x86_cpu_caps_decode(&features); // tests/mldr/cpu_caps_x86.c checks these bits
	const struct layout x86_64 = LAYOUT("x86_64", X86_64, USER_PAGE_SHIFT_64);
	check(fill(&x86_64, true, false) == host, x86_64.arch, "capabilities");
	// the same 64-bit mldr runs i386 guests
	const struct layout i386 = LAYOUT("i386", I386, USER_PAGE_SHIFT_32);
	check(fill(&i386, false, false) == host, i386.arch, "capabilities");
#endif
	return failures ? 1 : 0;
}
