/* Copyright (C) 2026 Lubos Dolezel */
/* Loads a library with relocated instructions away from its preferred address. */
#include <dlfcn.h>
#include <mach-o/dyld.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int failures;
static void check(int ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	failures += !ok;
}

int main(int argc, char** argv)
{
	void* library = argc > 1 ? dlopen(argv[1], RTLD_NOW) : NULL;
	if (!library) {
		printf("FAIL: dlopen: %s\n", argc > 1 ? dlerror() : "no library given");
		return 1;
	}
	int (*sum)(void) = (int (*)(void))dlsym(library, "textreloc_sum");
	int (*store)(int) = (int (*)(int))dlsym(library, "textreloc_store");
	const int* (*element)(int) = (const int* (*)(int))dlsym(library, "textreloc_element");
	const int* (*far_element)(void) = (const int* (*)(void))dlsym(library, "textreloc_far");
	const char* (*text)(void) = (const char* (*)(void))dlsym(library, "textreloc_text");
	if (!sum || !store || !element || !far_element || !text) {
		printf("FAIL: dlsym: %s\n", dlerror());
		return 1;
	}

	intptr_t slide = 0;
	uint32_t i;
	for (i = 0; i < _dyld_image_count(); i++)
		if (strstr(_dyld_get_image_name(i), "libtextreloc"))
			slide = _dyld_get_image_vmaddr_slide(i);
	check(slide != 0, "the library is not at its preferred address");
	check(sum() == 10, "loads through a relocated address");
	check(store(5) == 5 + 82, "stores through a relocated address");
	check(*element(12345) == 5, "the address of an element");
	check(far_element() == element(9000), "an address whose low half is on the other side of 0x8000");
	check(!strcmp(text(), "text of the library"), "the address of a constant");
	return failures != 0;
}
