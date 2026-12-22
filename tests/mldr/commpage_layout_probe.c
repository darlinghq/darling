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

CONSTANT(GUEST, BASE, _COMM_PAGE_START_ADDRESS)
CONSTANT(GUEST, THIS_VERSION, _COMM_PAGE_THIS_VERSION)
OFFSET(VERSION)
OFFSET(CPU_CAPABILITIES64)
OFFSET(CPU_CAPABILITIES)
OFFSET(NCPUS)
OFFSET(ACTIVE_CPUS)
OFFSET(PHYSICAL_CPUS)
OFFSET(LOGICAL_CPUS)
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
