/* Copyright (C) 2026 Lubos Dolezel */
/* A prebound PowerPC library that does not get its preferred address. A library linked with prebinding (Mac OS X before 10.4,
   ld -prebind) describes each lazy pointer with a local relocation of type PPC_RELOC_PB_LA_PTR (<mach-o/ppc/reloc.h>) that holds the
   pointer's unbound value, the address of the binding stub. When the library has to be moved, or its prebinding is out of date, dyld
   sets each such pointer to that value plus the slide; the relocation is not a rebase of its own. libprebound_a.dylib and
   libprebound_b.dylib are two copies of one such library made for the same address (build.sh, make_prebound.py), so the second
   one to be loaded is always moved. The program loads both and calls through the lazy pointer of each.

   Prints PASS and exits with 0; prints the dlerror text, or the wrong result, and FAIL otherwise.
   Run: darling shell <output>/ppc_prebound <output> */
#include <dlfcn.h>
#include <stdio.h>

static int check(const char *dir, const char *name)
{
	char path[1024];
	void *lib;
	int (*value)(const char *);

	snprintf(path, sizeof path, "%s/%s", dir, name);
	lib = dlopen(path, RTLD_NOW | RTLD_LOCAL);
	if (lib == NULL) {
		printf("%s: %s\n", name, dlerror());
		return 1;
	}
	value = (int (*)(const char *))dlsym(lib, "pb_value");
	if (value == NULL) {
		printf("%s: no pb_value: %s\n", name, dlerror());
		return 1;
	}
	if (value("41") != 42) {
		printf("%s: pb_value(\"41\") is %d, not 42\n", name, value("41"));
		return 1;
	}
	printf("%s: loaded and called\n", name);
	return 0;
}

int main(int argc, char **argv)
{
	int failures;

	if (argc != 2) {
		printf("usage: ppc_prebound <directory of the libraries>\nFAIL\n");
		return 2;
	}
	failures = check(argv[1], "libprebound_a.dylib");
	failures += check(argv[1], "libprebound_b.dylib");
	printf(failures ? "FAIL\n" : "PASS\n");
	return failures != 0;
}
