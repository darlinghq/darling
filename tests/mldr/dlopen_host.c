// Copyright (C) 2026 Darling contributors
//
// dlopen_host (src/startup/mldr/elfcalls/dlopen_host.c): a library of Darling's own ("libdarling-*") that the host's dlopen
// does not find by its bare soname is found next to mldr's libraries, in <mldr's directory>/../lib and
// <mldr's directory>/../../../lib; no other name is looked for there. PROBE_ROOT has lib/ with two copies of one
// small library, libdarling-dlopen-probe.so and libother-dlopen-probe.so, and bin/ and usr/libexec/darling/ as the two
// places mldr is installed at.
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <dlfcn.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "dlopen_host.h"

static int failures;
static void check(int ok, const char* what)
{
	if (!ok)
	{
		printf("FAIL: %s\n", what);
		failures++;
	}
}

// (the library is unloaded again: a loaded library is found by its soname, which would hide a failed retry later on)
static int provides_probe(void* handle)
{
	const int ok = handle != NULL && dlsym(handle, "dlopen_probe") != NULL;
	if (handle != NULL)
		dlclose(handle);
	return ok;
}

int main(void)
{
	const char* own = "libdarling-dlopen-probe.so";
	const char* other = "libother-dlopen-probe.so";

	// the premise: the host's dlopen does not find either by its bare name
	check(dlopen(own, RTLD_LAZY) == NULL && dlopen(other, RTLD_LAZY) == NULL, "the host's dlopen does not find the probe libraries");

	check(provides_probe(dlopen_host_from(own, PROBE_ROOT "/bin")), "libdarling-*: found at <dir>/../lib (mldr in bin/)");
	check(provides_probe(dlopen_host_from(own, PROBE_ROOT "/usr/libexec/darling")),
		"libdarling-*: found at <dir>/../../../lib (mldr in usr/libexec/darling/)");
	check(dlopen_host_from(other, PROBE_ROOT "/bin") == NULL && dlopen_host_from(other, PROBE_ROOT "/usr/libexec/darling") == NULL,
		"another name is not looked for there, though the file is");

	const char* slashed = "libdarling-foo/bar";
	check((mkdir(PROBE_ROOT "/lib/libdarling-foo", 0755) == 0 || errno == EEXIST) &&
		(symlink("../libdarling-dlopen-probe.so", PROBE_ROOT "/lib/libdarling-foo/bar") == 0 || errno == EEXIST),
		"slash probe fixture in <root>/lib/libdarling-foo/bar");
	check(dlopen(slashed, RTLD_LAZY) == NULL &&
		dlopen_host_from(slashed, PROBE_ROOT "/bin") == NULL &&
		dlopen_host_from(slashed, PROBE_ROOT "/usr/libexec/darling") == NULL,
		"libdarling-foo/bar: a name with a slash is not looked for next to mldr, though the file is");

	void* missing = dlopen_host_from("libdarling-no-such-library.so", PROBE_ROOT "/bin");
	const char* err = dlerror();
	check(missing == NULL && err != NULL && strstr(err, "libdarling-no-such-library.so") != NULL,
		"a library that is not there fails with the host's own error");
	check(dlopen_host_from(own, NULL) == NULL, "no directory of mldr, no retry");
	check(dlopen_host(own) == NULL, "this program is not installed next to a lib directory with the probe");

	if (failures)
	{
		printf("%d failures\n", failures);
		return 1;
	}
	printf("PASS\n");
	return 0;
}
