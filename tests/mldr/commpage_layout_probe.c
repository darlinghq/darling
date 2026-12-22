// The commpage as a guest sees it: compiled by run-commpage-layout-test.sh for a Darwin target with xnu's own headers,
// and only its constants are read (by commpage_layout.c, on the host).
#define PRIVATE
#if defined(__arm64__)
#include <arm/cpu_capabilities.h>
#else
#include <i386/cpu_capabilities.h>
#endif

#define CONSTANT2(arch, name, value) const unsigned long long G_##arch##_##name = (value);
#define CONSTANT(arch, name, value) CONSTANT2(arch, name, value)
#define OFFSET(name) CONSTANT(GUEST, name, _COMM_PAGE_##name - _COMM_PAGE_START_ADDRESS)

// Apple's offsets of the fields mldr fills, so that a header that moves one fails here and not only in a guest
#define AT(name, offset) _Static_assert(_COMM_PAGE_##name - _COMM_PAGE_START_ADDRESS == (offset), #name);
AT(SIGNATURE, 0x000)
AT(CPU_CAPABILITIES64, 0x010)
AT(VERSION, 0x01E)
AT(CPU_CAPABILITIES, 0x020)
AT(NCPUS, 0x022)
AT(CACHE_LINESIZE, 0x026)
AT(ACTIVE_CPUS, 0x034)
AT(PHYSICAL_CPUS, 0x035)
AT(LOGICAL_CPUS, 0x036)
AT(MEMORY_SIZE, 0x038)
#if defined(__arm64__)
AT(USER_PAGE_SHIFT_32, 0x024)
AT(USER_PAGE_SHIFT_64, 0x025)
AT(CPU_CLUSTERS, 0x02F)
AT(KERNEL_PAGE_SHIFT, 0x037)
AT(CPU_TO_CLUSTER, 0x200)
_Static_assert(_COMM_PAGE_START_ADDRESS == 0x0000000FFFFFC000ULL, "base");
#else
AT(CPU_CLUSTERS, 0x037)
AT(KERNEL_PAGE_SHIFT, 0x04D)
AT(USER_PAGE_SHIFT_32, 0x04E)
AT(USER_PAGE_SHIFT_64, 0x04E)
AT(CPU_TO_CLUSTER, 0x108)
#if defined(__x86_64__)
_Static_assert(_COMM_PAGE_START_ADDRESS == 0x00007fffffe00000ULL, "base");
#else
_Static_assert(_COMM_PAGE_START_ADDRESS == 0xffff0000UL, "base");
#endif
#endif

CONSTANT(GUEST, BASE, _COMM_PAGE_START_ADDRESS)
CONSTANT(GUEST, THIS_VERSION, _COMM_PAGE_THIS_VERSION)
OFFSET(VERSION)
OFFSET(CPU_CAPABILITIES64)
OFFSET(CPU_CAPABILITIES)
OFFSET(NCPUS)
OFFSET(ACTIVE_CPUS)
OFFSET(PHYSICAL_CPUS)
OFFSET(LOGICAL_CPUS)
OFFSET(CACHE_LINESIZE)
OFFSET(CPU_CLUSTERS)
OFFSET(CPU_TO_CLUSTER)
OFFSET(MEMORY_SIZE)
OFFSET(KERNEL_PAGE_SHIFT)
OFFSET(USER_PAGE_SHIFT_32)
OFFSET(USER_PAGE_SHIFT_64)
#if defined(__arm64__)
CONSTANT(GUEST, CAP_NEON, kHasAdvSIMD)
CONSTANT(GUEST, CAP_EVENT, kHasEvent)
CONSTANT(GUEST, CAP_FP16, kHasFeatFP16)
CONSTANT(GUEST, CAP_LSE, kHasFeatLSE)
CONSTANT(GUEST, CAP_CRC32, kHasARMv8Crc32)
CONSTANT(GUEST, CAP_CRYPTO, kHasARMv8Crypto)
CONSTANT(GUEST, CAP_SHA512, kHasFeatSHA512)
CONSTANT(GUEST, CAP_SHA3, kHasFeatSHA3)
CONSTANT(GUEST, CAP_DIT, kHasFeatDIT)
CONSTANT(GUEST, CAP_SB, kHasFeatSB)
#else
CONSTANT(GUEST, CAP_64BIT, k64Bit)
CONSTANT(GUEST, CAP_TRANSLATED, kIsTranslated)
#endif
