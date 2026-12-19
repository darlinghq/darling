/* SPDX-License-Identifier: GPL-3.0-only */
/* Ours only: the storage block must hold the whole template (needs the template to be 2568 bytes, one past a 2560 heap class). */
#include <stdio.h>
extern unsigned long malloc_size(const void *);
__thread char blob[2568];
int main(void)
{
	blob[2567] = 1;
	printf("storage holds the template: %s\n", malloc_size(blob) >= sizeof blob ? "yes" : "NO");
	return 0;
}
