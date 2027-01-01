// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The SANE packages of the 68k emulation (src/startup/mldr/emu/m68k), for C. Each works on a memory of its own, in which only the operands of
// the call exist, and is entered with the stack pointer at the return address. False if it does not know the opword.
#ifndef IIGS_SANE_PACKAGES_H
#define IIGS_SANE_PACKAGES_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct iigs_sane_memory {
	uint8_t (*read)(void *context, uint32_t address);
	void (*write)(void *context, uint32_t address, uint8_t value);
	void *context;
};
typedef bool iigs_sane_package(const struct iigs_sane_memory *memory, uint32_t stack, uint8_t *status, uint32_t *d0);
iigs_sane_package iigs_sane_fp68k, iigs_sane_elems68k, iigs_sane_decstr68k;

#ifdef __cplusplus
}
#endif

#endif
