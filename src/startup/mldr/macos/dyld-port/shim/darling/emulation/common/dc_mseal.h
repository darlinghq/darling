/* SPDX-License-Identifier: APSL-2.0 */
/* Portions Copyright (c) Darling contributors. Licensed under the Apple Public Source License Version 2.0 (https://www.opensource.apple.com/apsl/). */
/* macOS has no mseal(): the hook in hooks.c reports ENOSYS and dyld warns once. */
#pragma once
#include <stddef.h>
int __darling_mseal_range(void *addr, size_t len, int prot);
