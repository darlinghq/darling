// CFLAGS: -framework CoreServices
// Copyright (C) 2026 Darling developers
//
// CarbonCore exports GetForkPhysicalInfo (it is listed in the SDK's CarbonCore.tbd) but no public header
// declares it. Darling does not implement it: it returns unimpErr (-4). This test checks that a program
// that imports the symbol links and loads, and that the symbol is found at run time. It has not been
// run on macOS, where the function is implemented and the result differs.
#include <CoreServices/CoreServices.h>
#include <dlfcn.h>
#include <stdio.h>

// No public prototype exists, so declare it without parameters.
extern OSErr GetForkPhysicalInfo();

typedef OSErr (*AnyArgsFn)(long, long, long, long);

static int g_failures = 0;

#define CHECK(cond) do { \
	if (!(cond)) { \
		printf("FAIL %d: %s\n", __LINE__, #cond); \
		g_failures++; \
	} \
} while (0)

int main(void)
{
	// Linked call: the program only loads if the symbol is exported.
	CHECK(GetForkPhysicalInfo() == unimpErr);

	AnyArgsFn fn = (AnyArgsFn) dlsym(RTLD_DEFAULT, "GetForkPhysicalInfo");
	CHECK(fn != NULL);
	if (fn)
		CHECK(fn(-1, 0, 0, 0) == unimpErr);

	// Negative: a symbol that is not exported stays unresolved.
	CHECK(dlsym(RTLD_DEFAULT, "GetForkPhysicalInfoDoesNotExist") == NULL);

	printf("%s\n", g_failures == 0 ? "PASS" : "FAIL");
	return g_failures == 0 ? 0 : 1;
}
