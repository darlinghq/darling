/* SPDX-License-Identifier: GPL-3.0-only */
/* Ours only: a thread-local variable aligned to 32 is refused loudly (the block is only 16-aligned). Expect status 73. */
#include <stdio.h>
__thread char a32 __attribute__((aligned(32))) = 1;
int main(void) { printf("a32 at %p\n", (void *)&a32); return a32; }
