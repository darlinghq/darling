/* SPDX-License-Identifier: GPL-3.0-only */
/* The seam between the host-testable core of LaunchCFMApp and the machine under it. The launcher fills
   it with mmap, mprotect, dlopen/dlsym, malloc and the PowerPC thunk; the tests fill it with fakes.
   Every address that crosses it is a uint32 guest address: in the ppc guest, a host address below 4 GiB. */
#ifndef CFM_HOST_H
#define CFM_HOST_H

#include <stdint.h>

#define CFM_PAGE_SHIFT 12  /* the guest page, src/startup/mldr/emu/emu_guest_alloc32.h */
#define CFM_PAGE_SIZE (1u << CFM_PAGE_SHIFT)

enum cfm_prot { CFM_PROT_READ = 1, CFM_PROT_WRITE = 2, CFM_PROT_EXEC = 4 };

#endif
