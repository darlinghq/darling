/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef DARLING_MLDR_EMU_ARM64_H
#define DARLING_MLDR_EMU_ARM64_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

struct load_results;
struct elf_calls;

// The AArch64 Linux thread control block has two reserved pointer words.
// libsystem_kernel publishes Darwin TSD in the following slot.
#define EMU_ARM64_TSD_SLOT_OFFSET 16UL
// The thread's CPU number, as the cpu_id_start and cpu_id fields of a Linux struct rseq (two 32-bit words), which the
// guest reads like a native thread's rseq area (darling_rseq_cpu_offset in the apple vector).
#define EMU_ARM64_RSEQ_CPU_OFFSET 24UL

uintptr_t emu_arm64_setup_commpage(void);
// "no backend library NAME" if the backend cannot be opened, else NULL
const char* emu_arm64_missing_backend(void);
uintptr_t emu_arm64_elfcalls(const struct elf_calls* calls);
void emu_arm64_register_memory(uintptr_t start, size_t size, int prot);
// The loader mapped [start, start + size) executable from fd at offset (for the persistent translation cache).
void emu_arm64_note_image(uintptr_t start, size_t size, int fd, off_t offset);
// Where the loader maps an emulated dyld (it has no address of its own), or 0 for anywhere.
uintptr_t emu_arm64_dylinker_address(void);
void emu_arm64_copy_arguments(struct load_results* lr);
void emu_arm64_start_main_thread(struct load_results* lr) __attribute__((noreturn));

struct emu_arm64_thread;
void* emu_arm64_host_thread_create(unsigned long stack_size, unsigned long object_size,
	void* entry, uintptr_t real_entry, uintptr_t arg1, uintptr_t arg2, uintptr_t arg3,
	struct emu_arm64_thread* thread, void* pth);
void emu_arm64_adopt_thread(struct emu_arm64_thread* thread, uintptr_t sp);
uint64_t emu_arm64_get_guest_signal_mask(void);
void emu_arm64_set_guest_signal_mask(uint64_t mask);
void emu_arm64_thread_rpc_guard(int fd);
void emu_arm64_thread_set_tsd(void* base, int flags);
unsigned int emu_arm64_thread_self(void);
bool emu_arm64_store_thread_port(uintptr_t tsd, int port);
void emu_arm64_release_guest_stack(void* base, size_t size);
void emu_arm64_run_thread(uintptr_t entry, uintptr_t pth, int port, uintptr_t real_entry,
	uintptr_t arg1, uintptr_t arg2, uintptr_t arg3) __attribute__((noreturn));

#endif
