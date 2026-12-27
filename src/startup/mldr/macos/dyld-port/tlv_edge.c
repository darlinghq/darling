/* SPDX-License-Identifier: GPL-3.0-only */
/* Ours only: the storage block must lie inside its heap block. The block starts 16 bytes into it (the hidden word before the variables is the
 * heap block's address), so the template must fit after that. */
#include <stdio.h>
extern unsigned long malloc_size(const void *);
__thread char blob[2568];
int main(void)
{
	blob[2567] = 1;
	char *b = blob;
	__asm__("" : "+r"(b)); /* the word before the block is not an element of blob */
	char *raw = ((char **)b)[-1];
	printf("storage holds the template: %s\n", malloc_size(raw) >= (unsigned long)(blob - raw) + sizeof blob ? "yes" : "NO");
	return 0;
}
