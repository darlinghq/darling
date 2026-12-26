/* SPDX-License-Identifier: GPL-3.0-only */
/* dlopen test library W: opens its sibling libZ by @loader_path, which only resolves against the calling dylib. */
extern void *dlopen(const char *, int);
void *w_open(void)
{
	void *h = dlopen("@loader_path/libZ.dylib", 2);
	__asm__ volatile("" : "+r"(h)); /* no tail call: the return address must lie in this dylib */
	return h;
}
