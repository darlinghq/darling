/* SPDX-License-Identifier: GPL-3.0-only */
/* dlopen test library X: a constructor that announces itself, a function, a data word. */
extern long write(int, const void *, unsigned long);
int x_data = 1234;
static void announce(void) __attribute__((constructor));
static void announce(void) { write(1, "x ctor\n", 7); }
int x_add(int a, int b) { return a + b; }
