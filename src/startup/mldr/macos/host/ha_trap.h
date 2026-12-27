/* SPDX-License-Identifier: GPL-3.0-only */
/* HA-trap: picks the raw-syscall shim for the host (sys_call6 and the sys_* wrappers); the trap instruction and numbering live in the shims.
 * An arm64 guest's own `svc #0x80` stubs are guest code and do not come from here. */
#ifndef MACMLDR_HA_TRAP_H
#define MACMLDR_HA_TRAP_H

#if defined(__aarch64__)
#include "../sys_arm64.h"
#elif defined(__x86_64__)
#include "../sys.h"
#else
#error "unsupported host architecture"
#endif

#endif
