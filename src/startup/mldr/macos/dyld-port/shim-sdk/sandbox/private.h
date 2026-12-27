/* SPDX-License-Identifier: APSL-2.0 */
#pragma once
typedef int sandbox_filter_type;
#define SANDBOX_FILTER_PATH 1
#define SANDBOX_CHECK_NO_REPORT 2
#ifdef __cplusplus
extern "C"
#endif
int sandbox_check(int pid, const char *op, sandbox_filter_type t, ...);
