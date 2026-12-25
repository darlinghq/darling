/* SPDX-License-Identifier: GPL-3.0-only */
/* Thread-local variables in a dylib the program opens with dlopen. */
static int plain = 5;
__thread int d_val = 99;
__thread int *d_ptr = &plain; /* a rebased pointer inside the template */
__thread char d_pad[3];
int d_get(void) { return d_val + *d_ptr; }
void d_set(int v) { d_val = v; d_pad[2] = 'z'; }
int *d_addr(void) { return &d_val; }
char d_pad_last(void) { return d_pad[2]; }
