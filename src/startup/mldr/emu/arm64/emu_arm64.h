/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef DARLING_MLDR_EMU_ARM64_H
#define DARLING_MLDR_EMU_ARM64_H

#include <stddef.h>
#include <stdint.h>

struct load_results;
struct elf_calls;

uintptr_t emu_arm64_setup_commpage(void);
uintptr_t emu_arm64_elfcalls(const struct elf_calls* calls);
void emu_arm64_register_memory(uintptr_t start, size_t size, int prot);
void emu_arm64_copy_arguments(struct load_results* lr);
void emu_arm64_start_main_thread(struct load_results* lr) __attribute__((noreturn));

#endif
