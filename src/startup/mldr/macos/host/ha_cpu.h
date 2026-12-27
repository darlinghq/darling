/* SPDX-License-Identifier: GPL-3.0-only */
/* HA-cpu: what the host CPU is called, as uname, sysctl hw.machine and clang -arch spell it. */
#ifndef MACMLDR_HA_CPU_H
#define MACMLDR_HA_CPU_H

#if defined(__aarch64__)
#define HA_CPU_NAME "arm64"
#elif defined(__x86_64__)
#define HA_CPU_NAME "x86_64"
#else
#error "unsupported host architecture"
#endif

#endif
