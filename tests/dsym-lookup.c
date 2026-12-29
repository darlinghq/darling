// Copyright (C) 2026 Lubos Dolezel
// DBGCopyFullDSYMURLForUUID() finds the dSYM bundle next to an executable, also when its path is not plain ASCII, and
// writes nothing to standard error when there is none: LLDB asks for every image of the process it debugs.
// A guest test for Darling: it takes the lookup next to the executable for granted, which macOS leaves to Spotlight.
// Build for Darling with -framework CoreFoundation; exits 0 and prints PASS if all is right.
#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static CFURLRef (*lookup)(CFUUIDRef uuid, CFURLRef executable);
static int failed;

static void look(CFUUIDRef uuid, const char *path, int expected)
{
	CFURLRef executable = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *)path, strlen(path), false);
	CFURLRef found = lookup(uuid, executable);
	char got[1024] = "", wanted[1024];
	struct stat a, b;

	snprintf(wanted, sizeof(wanted), "%s.dSYM", path);
	if (found)
		CFURLGetFileSystemRepresentation(found, true, (UInt8 *)got, sizeof(got));
	// the same directory: CoreFoundation gives file names in decomposed form
	if (expected ? stat(got, &a) != 0 || stat(wanted, &b) != 0 || a.st_ino != b.st_ino : found != NULL) {
		printf("FAIL %s: got \"%s\"\n", path, got);
		failed = 1;
	}
	if (found)
		CFRelease(found);
	CFRelease(executable);
}

int main(void)
{
	char directory[] = "/tmp/dsym-lookup.XXXXXX", path[256], bundle[300];
	const char *names[] = { "plain", "p\u0159\u00edklad" };
	void *framework = dlopen("/System/Library/PrivateFrameworks/DebugSymbols.framework/DebugSymbols", RTLD_NOW);

	lookup = framework ? dlsym(framework, "DBGCopyFullDSYMURLForUUID") : NULL;
	if (!lookup || !mkdtemp(directory)) {
		printf("FAIL: cannot start\n");
		return 1;
	}
	FILE *captured = tmpfile();
	int saved = dup(STDERR_FILENO);
	dup2(fileno(captured), STDERR_FILENO);

	for (int i = 0; i < 2; i++) {
		CFUUIDRef uuid = CFUUIDCreate(NULL);
		snprintf(path, sizeof(path), "%s/%s", directory, names[i]);
		snprintf(bundle, sizeof(bundle), "%s.dSYM", path);
		look(uuid, path, 0);
		mkdir(bundle, 0755);
		look(uuid, path, 1);
		look(NULL, path, 1);
		rmdir(bundle);
		CFRelease(uuid);
	}
	rmdir(directory);

	dup2(saved, STDERR_FILENO);
	struct stat st;
	fstat(fileno(captured), &st);
	if (st.st_size != 0) {
		printf("FAIL: %lld bytes on standard error\n", (long long)st.st_size);
		failed = 1;
	}
	if (!failed)
		printf("PASS\n");
	return failed;
}
