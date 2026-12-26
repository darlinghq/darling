/* SPDX-License-Identifier: APSL-2.0 */
/* macOS has no mseal(): the hook in hooks.c reports ENOSYS and dyld warns once. */
#pragma once
#include <stddef.h>
int __darling_mseal_range(void *addr, size_t len, int prot);
