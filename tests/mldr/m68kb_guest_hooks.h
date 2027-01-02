// Forced into cfm_m68k_stub.c when a host test builds it (tests/mldr/m68kb_guest.c): other names for its functions, because the
// test's process has the engine's own m68k_create and the rest, and the time and the zone that the test says.
#include <stdint.h>
#define CFM_M68K_STUB_NAME(n) stub_##n
int64_t stub_test_time(void);
uint32_t stub_test_zone(void);
#define CFM_M68K_STUB_TIME() stub_test_time()
#define CFM_M68K_STUB_ZONE() stub_test_zone()
const uint8_t* stub_test_guest(uint32_t address);
#define CFM_M68K_STUB_GUEST(a) stub_test_guest(a)
