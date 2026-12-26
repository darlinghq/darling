/* SPDX-License-Identifier: APSL-2.0 */
/* Portions Copyright (c) Darling contributors. Licensed under the Apple Public Source License Version 2.0 (https://www.opensource.apple.com/apsl/). */
#pragma once
typedef int sandbox_filter_type;
#define SANDBOX_FILTER_PATH 1
#define SANDBOX_CHECK_NO_REPORT 2
#ifdef __cplusplus
extern "C"
#endif
int sandbox_check(int pid, const char *op, sandbox_filter_type t, ...);
