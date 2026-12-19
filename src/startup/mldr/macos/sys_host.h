/* SPDX-License-Identifier: GPL-3.0-only */
/* Picks the raw-syscall shim for the architecture being compiled for. */
#ifndef MACMLDR_SYS_HOST_H
#define MACMLDR_SYS_HOST_H

#if defined(__aarch64__)
#include "sys_arm64.h"
#elif defined(__x86_64__)
#include "sys.h"
#else
#error "unsupported host architecture"
#endif

#endif
