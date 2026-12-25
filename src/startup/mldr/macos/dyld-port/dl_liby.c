/* SPDX-License-Identifier: GPL-3.0-only */
/* dlopen test library Y: depends on X, so dlopen of Y must load X from the root as well. */
extern long write(int, const void *, unsigned long);
extern int x_add(int, int);
static void announce(void) __attribute__((constructor));
static void announce(void) { write(1, "y ctor\n", 7); }
int y_via_x(int a) { return x_add(a, 1); }
