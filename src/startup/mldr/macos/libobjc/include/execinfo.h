/* SPDX-License-Identifier: GPL-3.0-only */
/* backtrace and its two formatters, from their public signatures; libSystem exports all three. */
#ifndef LS_EXECINFO_H
#define LS_EXECINFO_H
#ifdef __cplusplus
extern "C" {
#endif
int backtrace(void **buffer, int size);
char **backtrace_symbols(void *const *buffer, int size);
void backtrace_symbols_fd(void *const *buffer, int size, int fd);
#ifdef __cplusplus
}
#endif
#endif
