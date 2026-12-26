/* SPDX-License-Identifier: GPL-3.0-only */
/* Ours only: thread-local variables aligned to 32 and to 4096 sit on aligned addresses (a block that is only 16-aligned misses 4096 almost always). */
#include <stdint.h>
#include <stdio.h>
__thread char a32 __attribute__((aligned(32))) = 1;
__thread char a4k[8] __attribute__((aligned(4096))) = { 2 };
static uintptr_t opaque(const void *p) { uintptr_t v = (uintptr_t)p; __asm__("" : "+r"(v)); return v; } /* the compiler may not assume the attribute holds */
int main(void)
{
	printf("aligned: %s %s\n", (opaque(&a32) & 31) == 0 ? "yes" : "NO", (opaque(a4k) & 4095) == 0 ? "yes" : "NO");
	return a32 + a4k[0] - 3;
}
