/* SPDX-License-Identifier: GPL-3.0-only */
/* Standard C assert.h for the private libSystem; __assert_rtn is declared only (callers build with -DNDEBUG). */
#ifndef LS_ASSERT_H
#define LS_ASSERT_H
#ifdef __cplusplus
extern "C" {
#endif
void __assert_rtn(const char *, const char *, int, const char *) __attribute__((__noreturn__));
#ifdef __cplusplus
}
#endif
#endif
#undef assert
#ifdef NDEBUG
#define assert(expr) ((void)0)
#else
#define assert(expr) ((expr) ? (void)0 : __assert_rtn(__func__, __FILE__, __LINE__, #expr))
#endif
