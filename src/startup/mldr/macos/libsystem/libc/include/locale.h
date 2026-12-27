/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal locale.h for the private libSystem: only the "C" and "POSIX" locales exist (see libc/glue/misc.c). */
#ifndef LS_LOCALE_H
#define LS_LOCALE_H
#define LC_ALL 0
#define LC_COLLATE 1
#define LC_CTYPE 2
#define LC_MONETARY 3
#define LC_NUMERIC 4
#define LC_TIME 5
#define LC_MESSAGES 6
#ifdef __cplusplus
extern "C" {
#endif
char *setlocale(int, const char *);
#ifdef __cplusplus
}
#endif
#endif
