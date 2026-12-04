#ifndef _COMMPAGE_H
#define _COMMPAGE_H
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void commpage_setup(bool _64bit);
// x86_on_arm64: the guest is x86 code (x86_64, or i386 with !_64bit) run by the FEXCore shim on an aarch64 host.
void commpage_setup_arch(bool _64bit, bool x86_on_arm64);
unsigned long commpage_address(bool _64bit);
unsigned long commpage_address_arch(bool _64bit, bool x86_on_arm64);
unsigned long commpage_length(bool _64bit);
unsigned long commpage_length_arch(bool _64bit, bool x86_on_arm64);

#ifdef __cplusplus
}
#endif

#endif

