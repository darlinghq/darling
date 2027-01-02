#ifndef _COMMPAGE_H
#define _COMMPAGE_H
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// A CPU count as the one byte the commpage has for it
uint8_t commpage_cpu_count(long count);
// The CPUs this process may run on, as the commpage has them (_COMM_PAGE_ACTIVE_CPUS)
uint8_t commpage_active_cpu_count(void);
// The boot time the commpage carries (_COMM_PAGE_BOOTTIME_USEC), in microseconds: the host's boot time in whole
// seconds, the value kern.boottime reports.
uint64_t commpage_boottime_usec(void);
void commpage_setup(bool _64bit);
// emulated_x86: the guest is x86 code (x86_64, or i386 with !_64bit) run by the emulator backend on a host of
// another architecture: it gets the x86 commpage layout and address, not the host's.
void commpage_setup_arch(bool _64bit, bool emulated_x86);
unsigned long commpage_address(bool _64bit);
unsigned long commpage_address_arch(bool _64bit, bool emulated_x86);
unsigned long commpage_length(bool _64bit);
unsigned long commpage_length_arch(bool _64bit, bool emulated_x86);

#ifdef __cplusplus
}
#endif

#endif

