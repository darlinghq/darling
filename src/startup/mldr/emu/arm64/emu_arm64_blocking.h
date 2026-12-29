/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef DARLING_MLDR_ARM64_BLOCKING_H
#define DARLING_MLDR_ARM64_BLOCKING_H

#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <ucontext.h>

// Host system calls made for the guest that can sleep.
//
// The host handler only records a signal; the guest's handler runs once the thread is back in the emulator. A
// sleeping system call therefore has to end for every recorded signal, also for one the guest wants to restart
// calls (SA_RESTART), which the host kernel would restart before the guest's handler has run.
//
// The call returns the kernel's result (a negative errno on failure), or -EMU_ARM64_RESTART: the call has not
// happened or has to start again, after the guest's handler. The guest's SVC instruction is then executed again.
#define EMU_ARM64_RESTART 512 // no errno has this value

long emu_arm64_blocking_call(long number, long a, long b, long c, long d, long e, long f);

// The calling thread's signals: the recorded ones, and the guest's mask.
void emu_arm64_blocking_adopt(const _Atomic uint64_t* captured, const uint64_t* mask);

// For the host signal handler, after it recorded a signal: if the signal arrived in a blocking call that has not
// happened yet, or that the kernel is about to restart, the call returns -EMU_ARM64_RESTART instead.
void emu_arm64_blocking_interrupt(ucontext_t* context);

#endif
