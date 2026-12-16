// Copyright (C) 2026 Lubos Dolezel
//
// CreateResFile and OpenResFile (Inside Macintosh: More Macintosh Toolbox, Resource Manager): a file named in the default directory is
// made as a resource file and opened; a name that is not there is -1 with fnfErr from ResError.
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifdef __LP64__
int main(void)
{
	printf("PASSED (the classic Resource Manager calls: 32-bit only)\n");
	return 0;
}
#else

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

int main(void)
{
	char dir[] = "/tmp/resfile-default-dir.XXXXXX";
	Str255 name = "\010new.rsrc", missing = "\014missing.rsrc";

	CHECK(mkdtemp(dir) != NULL && chdir(dir) == 0);
	CHECK(OpenResFile(missing) == -1 && ResError() == fnfErr);
	CreateResFile(name);
	CHECK(ResError() == noErr);
	short ref = OpenResFile(name);
	CHECK(ref > 0 && ResError() == noErr);
	if (ref > 0)
		CloseResFile(ref);
	unlink("new.rsrc");
	chdir("/");
	rmdir(dir);
	printf(g_failures ? "FAILED: %d\n" : "PASSED\n", g_failures);
	return g_failures != 0;
}
#endif
