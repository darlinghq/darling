/* SPDX-License-Identifier: GPL-3.0-only */
/* HA-abi: the host's calling convention at the one place the launcher leaves it: the jump into a guest entry point on a fresh stack. */
#ifndef MACMLDR_HA_ABI_H
#define MACMLDR_HA_ABI_H

#if defined(__aarch64__)
#define HA_ABI_JUMP(sp, entry) __asm__ volatile("mov sp, %0\n\tbr %1" :: "r"(sp), "r"(entry) : "memory")
#elif defined(__x86_64__)
#define HA_ABI_JUMP(sp, entry) __asm__ volatile("mov %0, %%rsp\n\tjmp *%1" :: "r"(sp), "r"(entry) : "memory")
#else
#error "unsupported host architecture"
#endif

#endif
