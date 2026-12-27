/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef LS_SETJMP_H
#define LS_SETJMP_H
#if defined(__ppc__) || defined(__powerpc__)
typedef int jmp_buf[64];
typedef int sigjmp_buf[65];
#else
typedef int jmp_buf[48];
typedef int sigjmp_buf[49];
#endif
#ifdef __cplusplus
extern "C" {
#endif
int setjmp(jmp_buf);
void longjmp(jmp_buf, int) __attribute__((__noreturn__));
int _setjmp(jmp_buf);
void _longjmp(jmp_buf, int) __attribute__((__noreturn__));
int sigsetjmp(sigjmp_buf, int);
void siglongjmp(sigjmp_buf, int) __attribute__((__noreturn__));
#ifdef __cplusplus
}
#endif
#endif
