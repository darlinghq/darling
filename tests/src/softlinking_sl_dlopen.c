// CFLAGS:
// _sl_dlopen(const char* const paths[], char** errorMessage): first loadable path wins,
// NULL plus a malloc'd message otherwise. Resolved by install path so DYLD_FRAMEWORK_PATH
// can select which SoftLinking build is under test.

#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
#define check(cond) do { int ok_ = (cond); printf("%s: %s\n", ok_ ? "ok" : "FAIL", #cond); if (!ok_) failures++; } while (0)

typedef void* (*sl_dlopen_fn)(const char* const paths[], char** errorMessage);

int main(void)
{
	void* fw = dlopen("/System/Library/PrivateFrameworks/SoftLinking.framework/SoftLinking", RTLD_NOW);
	sl_dlopen_fn sl = fw ? (sl_dlopen_fn)dlsym(fw, "_sl_dlopen") : NULL;
	if (sl == NULL)
	{
		printf("FAIL: SoftLinking/_sl_dlopen not found: %s\n", dlerror());
		return 1;
	}
	Dl_info info;
	if (dladdr((void*)sl, &info))
	{
		printf("image: %s\n", info.dli_fname);
	}

	const char* missing[] = { "/nonexistent/sl-test-a.dylib", "/nonexistent/sl-test-b.dylib", NULL };
	char* err = (char*)0x1;
	void* h = sl(missing, &err);
	check(h == NULL);
	int set = err != NULL && err != (char*)0x1;
	check(set && err[0] != '\0');
	printf("error string: %s\n", set ? err : "(unset)");
	if (set) free(err);

	const char* present[] = { "/nonexistent/sl-test-a.dylib", "/usr/lib/libSystem.B.dylib", NULL };
	err = (char*)0x1;
	h = sl(present, &err);
	check(h != NULL);
	check(err == NULL);

	check(sl(missing, NULL) == NULL);

	const char* empty[] = { NULL };
	err = (char*)0x1;
	check(sl(empty, &err) == NULL);
	check(err != NULL && err != (char*)0x1 && err[0] != '\0');
	if (err != (char*)0x1) free(err);
	err = (char*)0x1;
	check(sl(NULL, &err) == NULL);
	check(err != NULL && err != (char*)0x1 && err[0] != '\0');
	if (err != (char*)0x1) free(err);

	printf("%s\n", failures ? "FAIL" : "PASS");
	return failures != 0;
}
