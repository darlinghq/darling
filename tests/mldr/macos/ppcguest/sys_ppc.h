/* SPDX-License-Identifier: GPL-3.0-only */
/* ld64 for ppc cannot emit stubs with compressed dyld info, so guests call libSystem through bound data pointers:
 * one bind per IMPORT, volatile keeps the call indirect. */
#define IMPORT(ret, name, args) extern ret name args; static ret (*volatile name##_imp) args = name
IMPORT(long, write, (int, const void *, unsigned long));
IMPORT(long, read, (int, void *, unsigned long));
IMPORT(int, open, (const char *, int, ...));
IMPORT(int, close, (int));
IMPORT(int, getpid, (void));
IMPORT(void, exit, (int));
IMPORT(void, _exit, (int));
IMPORT(void *, mmap, (void *, unsigned long, int, int, int, long long));
IMPORT(int, munmap, (void *, unsigned long));
IMPORT(int, mprotect, (void *, unsigned long, int));
IMPORT(long long, lseek, (int, long long, int));
IMPORT(int, nanosleep, (const void *, void *));
IMPORT(int *, __error, (void));
#define write write_imp
#define read read_imp
#define open open_imp
#define close close_imp
#define getpid getpid_imp
#define exit exit_imp
#define _exit _exit_imp
#define mmap mmap_imp
#define munmap munmap_imp
#define mprotect mprotect_imp
#define lseek lseek_imp
#define nanosleep nanosleep_imp
#define __error __error_imp
