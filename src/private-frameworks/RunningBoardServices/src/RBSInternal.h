/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Lubos Dolezel
 */

#pragma once

#include <stdint.h>
#include <sys/types.h>

// Kernel-assigned unique id of a process; 0 if the pid is not a live process.
__attribute__((visibility("hidden"))) uint64_t RBSProcessUniqueIdentity(pid_t pid);
