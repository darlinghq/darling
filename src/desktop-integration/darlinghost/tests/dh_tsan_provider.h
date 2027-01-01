// SPDX-License-Identifier: GPL-3.0-only
// Test build only: the provider under ThreadSanitizer (audio_channel.sh --tsan, -include of this file into every source of the provider).
// TSan does not see mach_vm_deallocate, so a later calloc can land on shadow memory of the unmapped range and die inside the sanitizer
// (known-issues.md); munmap is seen. The product code is not changed. symbolize=0 is compiled in: the provider starts with a clean
// environment, so TSAN_OPTIONS does not reach it, and atos hangs on a live process here.
#ifndef DH_TSAN_PROVIDER_H
#define DH_TSAN_PROVIDER_H
#include <mach/mach_vm.h>
#include <sys/mman.h>
static inline kern_return_t dh_tsan_unmap(mach_vm_address_t a, mach_vm_size_t n) { return munmap((void *)(uintptr_t)a, (size_t)n) ? KERN_FAILURE : KERN_SUCCESS; }
#define mach_vm_deallocate(task, a, n) dh_tsan_unmap((a), (n))
__attribute__((weak)) const char *__tsan_default_options(void);
__attribute__((weak)) const char *__tsan_default_options(void) { return "symbolize=0"; }
#endif
