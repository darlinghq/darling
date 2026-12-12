/* SPDX-License-Identifier: GPL-3.0-only */
/* A dylib with an initializer: it runs before the main program's, and writes through libSystem. */
extern long write(int fd, const void *buf, unsigned long n);
static void init(void) __attribute__((constructor));
static void init(void) { write(1, "lib ctor\n", 9); }
int lib_marker(void) { return 1; }
