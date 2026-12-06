/* SPDX-License-Identifier: GPL-3.0-only */
/* The library table of LaunchCFMApp's import resolution (cfm_resolve.c, GUESS L6) and the sentences for an
   import that was not found (cfm_status.c). */
#include "cfm_resolve.h"
#include "cfm_status.h"
#include "cfm_test.h"

#define LIBSYSTEM "/usr/lib/libSystem.B.dylib"

/* strcmp that a stub's NULL cannot crash */
static int streq(const char *a, const char *b)
{
	return a != NULL && strcmp(a, b) == 0;
}

static void test_table(void)
{
	CHECK("StdCLib is libSystem", streq(cfm_library_path("StdCLib"), LIBSYSTEM));
	CHECK("MathLib is libSystem", streq(cfm_library_path("MathLib"), LIBSYSTEM));
	CHECK("InterfaceLib has no Mach-O mapping", cfm_library_path("InterfaceLib") == NULL);
	CHECK("CarbonLib has none either", cfm_library_path("CarbonLib") == NULL);
	CHECK("the match is case sensitive", cfm_library_path("stdclib") == NULL && cfm_library_path("STDCLIB") == NULL);
	CHECK("and exact: no prefix, no suffix", cfm_library_path("StdCLi") == NULL && cfm_library_path("StdCLibX") == NULL
		&& cfm_library_path("StdCLib ") == NULL && cfm_library_path("") == NULL);
}

static void test_messages(void)
{
	char buf[200];
	struct cfm_miss m;

	memset(&m, 0, sizeof m);
	m.reason = CFM_MISS_LIBRARY; m.library = "NoSuchLib";
	CHECK("a missing library is named", (cfm_miss_message(&m, buf, sizeof buf), strcmp(buf,
		"library \"NoSuchLib\" has no Mach-O mapping") == 0));
	m.reason = CFM_MISS_SYMBOL; m.library = "StdCLib"; m.symbol = "nosuch"; m.symbol_class = 2;
	CHECK("a missing symbol is named with its library and class", (cfm_miss_message(&m, buf, sizeof buf), strcmp(buf,
		"symbol \"nosuch\" not found in \"StdCLib\" (class 2)") == 0));
	m.reason = CFM_MISS_NONE;
	CHECK("no miss is an empty message", cfm_miss_message(&m, buf, sizeof buf) == 0 && buf[0] == 0);
	m.reason = CFM_MISS_LIBRARY;
	CHECK("a short buffer is cut, not overrun", (cfm_miss_message(&m, buf, 6), strlen(buf) == 5));
}

int main(void)
{
	test_table();
	test_messages();
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
