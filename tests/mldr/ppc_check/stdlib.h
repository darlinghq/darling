#ifndef PPC_CHECK_STDLIB_H
#define PPC_CHECK_STDLIB_H
char *getenv(const char *);
unsigned long strtoul(const char *, char **, int);
void exit(int) __attribute__((noreturn));
#endif
