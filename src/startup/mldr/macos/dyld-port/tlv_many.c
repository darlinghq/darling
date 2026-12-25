/* SPDX-License-Identifier: GPL-3.0-only */
/* Ours only: dlopen N dylibs that each carry a thread-local variable, call each, print the sum. Usage: tlv_many N. */
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
int main(int argc, char **argv)
{
	long sum = 0;
	for (int i = 0; i < atoi(argv[1]); i++) {
		char path[64], name[32];
		snprintf(path, sizeof path, "/app/lib/libM%d.dylib", i);
		snprintf(name, sizeof name, "m_get_%d", i);
		void *h = dlopen(path, RTLD_NOW);
		int (*f)(void) = h ? (int (*)(void))dlsym(h, name) : 0;
		if (!f) { printf("load %d failed: %s\n", i, dlerror()); return 1; }
		sum += f();
	}
	printf("sum %ld\n", sum);
	return 0;
}
