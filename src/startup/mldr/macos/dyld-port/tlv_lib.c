/* SPDX-License-Identifier: GPL-3.0-only */
/* Thread-local variables in a dylib the program links against: initialised, zero filled, and an array. */
__thread int l_init = 7;
__thread int l_zero;
__thread short l_arr[40] = { 1, 2, 3 };
int l_get(void) { return l_init * 1000 + l_zero + l_arr[2]; }
void l_set(int v) { l_zero = v; l_arr[39] = (short)v; }
int l_last(void) { return l_arr[39]; }
int *l_addr(void) { return &l_init; }
