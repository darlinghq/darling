/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef LS_STDLIB_H
#define LS_STDLIB_H
#include <stddef.h>
#define EXIT_FAILURE 1
#define EXIT_SUCCESS 0
typedef struct { int quot, rem; } div_t;
typedef struct { long quot, rem; } ldiv_t;
typedef struct { long long quot, rem; } lldiv_t;
#ifndef alloca
#define alloca(size) __builtin_alloca(size)
#endif
#ifdef __cplusplus
extern "C" {
#endif
void *malloc(size_t);
void free(void *);
void *realloc(void *, size_t);
void *reallocf(void *, size_t);
void *calloc(size_t, size_t);
int posix_memalign(void **, size_t, size_t);
void *aligned_alloc(size_t, size_t);
void *valloc(size_t);
int abs(int);
long labs(long);
long long llabs(long long);
div_t div(int, int);
ldiv_t ldiv(long, long);
lldiv_t lldiv(long long, long long);
int atoi(const char *);
long atol(const char *);
long long atoll(const char *);
double atof(const char *);
long strtol(const char *__restrict, char **__restrict, int);
unsigned long strtoul(const char *__restrict, char **__restrict, int);
long long strtoll(const char *__restrict, char **__restrict, int);
unsigned long long strtoull(const char *__restrict, char **__restrict, int);
double strtod(const char *__restrict, char **__restrict);
float strtof(const char *__restrict, char **__restrict);
long double strtold(const char *__restrict, char **__restrict);
void qsort(void *, size_t, size_t, int (*)(const void *, const void *));
void *bsearch(const void *, const void *, size_t, size_t, int (*)(const void *, const void *));
void qsort_r(void *, size_t, size_t, void *, int (*)(void *, const void *, const void *));
int rand(void);
void srand(unsigned);
#define RAND_MAX 2147483647
char *getenv(const char *);
int setenv(const char *, const char *, int);
int unsetenv(const char *);
int atexit(void (*)(void));
void exit(int) __attribute__((__noreturn__));
void abort(void) __attribute__((__noreturn__));
unsigned int arc4random(void);
int rand_r(unsigned int *);
#ifdef __cplusplus
}
#endif
#endif
