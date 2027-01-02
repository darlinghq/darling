#ifndef PPC_CHECK_STDLIB_H
#define PPC_CHECK_STDLIB_H
char *getenv(const char *);
unsigned long strtoul(const char *, char **, int);
void exit(int) __attribute__((noreturn));
void *malloc(__SIZE_TYPE__);
void *calloc(__SIZE_TYPE__, __SIZE_TYPE__);
void *realloc(void *, __SIZE_TYPE__);
void free(void *);
#endif
