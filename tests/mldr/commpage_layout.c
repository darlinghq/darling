// Host-side check that mldr's commpage writer fills the fields where, and with the bits that, a guest built with
// xnu's headers reads them. guest_layout.h holds the constants run-commpage-layout-test.sh takes from those headers.
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#if defined(__aarch64__)
#include <sys/auxv.h>
#include <asm/hwcap.h>
#endif
#include "commpage.h"
#include "guest_layout.h"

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
	uint64_t version, caps64, caps32, ncpus, active, physical, logical, clusters, cpu_to_cluster, memory, kernel_shift,
		user_shift;
};

#define LAYOUT(arch, A, user) { arch, G_##A##_BASE, G_##A##_THIS_VERSION, G_##A##_VERSION, G_##A##_CPU_CAPABILITIES64, \
	G_##A##_CPU_CAPABILITIES, G_##A##_NCPUS, G_##A##_ACTIVE_CPUS, G_##A##_PHYSICAL_CPUS, G_##A##_LOGICAL_CPUS, \
	G_##A##_CPU_CLUSTERS, G_##A##_CPU_TO_CLUSTER, G_##A##_MEMORY_SIZE, G_##A##_KERNEL_PAGE_SHIFT, G_##A##_##user }

// Fills the page as mldr does and returns the guest's view of the capabilities, 0 if the layout cannot be read.
static uint64_t fill(const struct layout* l, bool is64, bool emulated_x86)
{
	const uint64_t offsets[] = { l->version, l->caps64, l->caps32, l->ncpus, l->active, l->physical, l->logical,
		l->clusters, l->cpu_to_cluster + 255, l->memory, l->kernel_shift, l->user_shift };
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
	uint16_t version;
	uint32_t caps32;
	uint64_t caps64, memory;
	memcpy(&version, page + l->version, sizeof(version));
	memcpy(&caps32, page + l->caps32, sizeof(caps32));
	memcpy(&caps64, page + l->caps64, sizeof(caps64));
	memcpy(&memory, page + l->memory, sizeof(memory));

	check(version == l->this_version, l->arch, "version");
	check(caps32 == (uint32_t) caps64, l->arch, "both capability words agree");
	check(page[l->ncpus] && page[l->active] && page[l->physical] && page[l->logical], l->arch, "CPU counts");
	check(page[l->clusters] == 1, l->arch, "one CPU cluster");
	static const uint8_t zero[256];
	check(memcmp(page + l->cpu_to_cluster, zero, sizeof(zero)) == 0, l->arch, "every CPU is in cluster 0");
	check(memory != 0, l->arch, "memory size");
	check(page[l->kernel_shift] == shift && page[l->user_shift] == shift, l->arch, "page shifts");
	return caps64;
}

int main(void)
{
#if defined(__aarch64__)
	const struct layout arm64 = LAYOUT("arm64", ARM64, USER_PAGE_SHIFT_64);
	const uint64_t caps = fill(&arm64, true, false);
	const unsigned long hwcap = getauxval(AT_HWCAP);
	const struct { uint64_t cap; unsigned long host; const char* name; } bits[] = {
		{ G_ARM64_CAP_NEON, HWCAP_FP, "AdvSIMD" },
		{ G_ARM64_CAP_EVENT, HWCAP_EVTSTRM, "event stream" },
		{ G_ARM64_CAP_FP16, HWCAP_FPHP, "FP16" },
		{ G_ARM64_CAP_LSE, HWCAP_ATOMICS, "LSE" },
		{ G_ARM64_CAP_CRC32, HWCAP_CRC32, "CRC32" },
		{ G_ARM64_CAP_CRYPTO, HWCAP_AES, "AES" },
		{ G_ARM64_CAP_SHA512, HWCAP_SHA512, "SHA512" },
		{ G_ARM64_CAP_SHA3, HWCAP_SHA3, "SHA3" },
		{ G_ARM64_CAP_DIT, HWCAP_DIT, "DIT" },
		{ G_ARM64_CAP_SB, HWCAP_SB, "SB" },
	};
	for (size_t i = 0; i < sizeof(bits) / sizeof(bits[0]); i++)
		check(!(caps & bits[i].cap) == !(hwcap & bits[i].host), "arm64 capability follows the host", bits[i].name);

	const struct layout x86_64 = LAYOUT("x86_64 (emulated)", X86_64, USER_PAGE_SHIFT_64);
	const uint64_t caps64 = fill(&x86_64, true, true);
	check((caps64 & G_X86_64_CAP_64BIT) && (caps64 & G_X86_64_CAP_TRANSLATED), x86_64.arch, "64-bit, translated");
	const struct layout i386 = LAYOUT("i386 (emulated)", I386, USER_PAGE_SHIFT_32);
	fill(&i386, false, true);
#else
	const struct layout x86_64 = LAYOUT("x86_64", X86_64, USER_PAGE_SHIFT_64);
	fill(&x86_64, true, false);
#endif
	return failures ? 1 : 0;
}
