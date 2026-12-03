// Copyright (C) 2026 Darling Developers
//
// Manual guest test (tests/src has no runner): compile it in a guest and run it.
//
// _os_eligibility_get_domain_answer lives in /usr/lib/system/libsystem_eligibility.dylib.
// Darling has no source of eligibility answers, so the call fails with a non-zero result. That
// result is a choice made in Darling, not a value observed on macOS, so the test only requires
// "non-zero". The prototype is private and unknown: the call goes through an unprototyped
// function pointer and no argument layout is checked.
#include <dlfcn.h>
#include <stdio.h>

static int failures;

static void check(const char *name, int ok)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", name);
	failures += !ok;
}

int main(void)
{
	void *lib = dlopen("/usr/lib/system/libsystem_eligibility.dylib", RTLD_NOW);
	check("libsystem_eligibility.dylib loads", lib != NULL);

	int (*fn)() = lib ? (int (*)())dlsym(lib, "os_eligibility_get_domain_answer") : NULL;
	check("it exports _os_eligibility_get_domain_answer", fn != NULL);
	if (fn)
		check("the call reports no answer: the result is non-zero", fn() != 0);

	printf("failures=%d\n", failures);
	return failures != 0;
}
