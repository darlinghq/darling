// Copyright (C) 2026 Darling Developers
//
// Guest test (x86_64 and i386), compiled with the host cross compiler and run with
// `darling shell`: it prints PASS or FAIL lines and exits non-zero on a failure.
//
// libsystem_eligibility.dylib is re-exported by libSystem on macOS and exports
// os_eligibility_get_domain_answer. Darling has no source of eligibility answers, so the call fails
// with a non-zero result. That result is a choice made in Darling, not a value observed on macOS, so
// the test only requires "non-zero". The prototype is private: the calls go through an unprototyped
// function and no argument layout is checked.
#include <dlfcn.h>
#include <stdio.h>

// A weak import is bound to address 0 when no library exports the symbol.
extern int os_eligibility_get_domain_answer() __attribute__((weak_import));

static int failures;

static void check(const char *name, int ok)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", name);
	failures += !ok;
}

int main(void)
{
	unsigned long long answer[2] = {0x1234, 0x5678};

	check("libSystem exports os_eligibility_get_domain_answer (the weak import is bound)",
		(void *)os_eligibility_get_domain_answer != NULL);
	if (os_eligibility_get_domain_answer)
		check("the symbol seen through libSystem reports no answer: the result is non-zero",
			os_eligibility_get_domain_answer(1UL, &answer[0], &answer[1]) != 0);

	void *lib = dlopen("/usr/lib/system/libsystem_eligibility.dylib", RTLD_NOW);
	check("libsystem_eligibility.dylib loads", lib != NULL);

	int (*fn)() = lib ? (int (*)())dlsym(lib, "os_eligibility_get_domain_answer") : NULL;
	check("it exports _os_eligibility_get_domain_answer", fn != NULL);
	if (fn)
		check("the call reports no answer: the result is non-zero", fn(1UL, &answer[0], &answer[1]) != 0);
	check("no call changes the out-parameters", answer[0] == 0x1234 && answer[1] == 0x5678);

	printf("failures=%d\n", failures);
	return failures != 0;
}
