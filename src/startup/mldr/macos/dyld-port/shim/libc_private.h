/* SPDX-License-Identifier: APSL-2.0 */
/* Portions Copyright (c) Darling contributors. Licensed under the Apple Public Source License Version 2.0 (https://www.opensource.apple.com/apsl/). */
#pragma once
#include <sys/stat.h>
#ifdef __cplusplus
extern "C" {
#endif
int open_with_subsystem(const char *, int);
int stat_with_subsystem(const char *, struct stat *);
void abort_report_np(const char *, ...);
#ifdef __cplusplus
}
#endif
