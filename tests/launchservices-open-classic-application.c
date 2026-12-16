// Copyright (C) 2026 Lubos Dolezel
//
// Guest test: a classic Mac OS application (a single file of Finder type 'APPL' with CODE resources) is launched by
// LaunchServices (LSOpenCFURLRef, LSOpenFromURLSpec with the application named) and by open(1). Launch Services
// Programming Guide and Reference: an application is a bundle or a file of type 'APPL'. LaunchServices runs it with
// the classic launcher, LaunchCFMApp. Also checked: a file that is not of type 'APPL', or of that type with no
// executable resource, is not an application (kLSApplicationNotFoundErr, nothing runs), and LSCopyItemInfoForURL
// reports an application.
//
//   t <data fork file> <resource fork file> <scratch directory>
// The fixture is built by tests/m68k-classic/a5base1/build.sh (its files a5base1 and a5base1.rsrc).
// Compile on the host with darling-guest-testing/scripts/guest-cc.sh -o t launchservices-open-classic-application.c
//   -framework CoreServices
#include <CoreServices/CoreServices.h>
#include <sys/wait.h>
#include <spawn.h>

#include "launchservices-classic-fixture.h"

extern char **environ;

static CFURLRef file_url(const char *path)
{
	return CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *) path, strlen(path), false);
}

static int run_open(const char *path)
{
	char *argv[] = { "open", (char *) path, NULL };
	pid_t pid;
	int status = 0;

	if (posix_spawn(&pid, "/usr/bin/open", NULL, NULL, argv, environ) != 0)
		return -1;
	waitpid(pid, &status, 0);
	return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

int main(int argc, char **argv)
{
	char dir[PATH_MAX], path[PATH_MAX];

	if (argc != 4)
	{
		printf("usage: %s DATAFORK RSRCFORK SCRATCHDIR\n", argv[0]);
		return 2;
	}
	snprintf(dir, sizeof(dir), "%s/lsclassic.XXXXXX", argv[3]);
	if (mkdtemp(dir) == NULL)
	{
		printf("FAIL: mkdtemp\n");
		return 2;
	}

	// An application with a space in its name, so that the URL needs percent-encoding.
	CHECK(fixture_make(dir, "Classic Program", argv[1], argv[2], "APPL", 0) == 0, "make the application");
	snprintf(path, sizeof(path), "%s/Classic Program", dir);

	LSItemInfoRecord info;
	CFURLRef url = file_url(path);
	OSStatus status = LSCopyItemInfoForURL(url, kLSRequestBasicFlagsOnly, &info);
	CHECK(status == noErr && (info.flags & kLSItemInfoIsApplication) && (info.flags & kLSItemInfoIsClassicApp),
		"LSCopyItemInfoForURL reports a classic application");

	// LSOpenCFURLRef
	fixture_clear_result(dir);
	CFURLRef launched = NULL;
	status = LSOpenCFURLRef(url, &launched);
	CHECK(status == noErr, "LSOpenCFURLRef succeeds");
	CHECK(launched != NULL, "LSOpenCFURLRef reports the launched application");
	if (launched)
		CFRelease(launched);
	CHECK(fixture_wait_result(dir, 60), "the application ran (LSOpenCFURLRef)");

	// LSOpenFromURLSpec, naming the application (how open -a and NSWorkspace do)
	fixture_clear_result(dir);
	LSLaunchURLSpec spec;
	memset(&spec, 0, sizeof(spec));
	spec.appURL = url;
	spec.launchFlags = kLSLaunchDefaults;
	status = LSOpenFromURLSpec(&spec, NULL);
	CHECK(status == noErr, "LSOpenFromURLSpec with appURL succeeds");
	CHECK(fixture_wait_result(dir, 60), "the application ran (LSOpenFromURLSpec)");

	// open(1)
	fixture_clear_result(dir);
	CHECK(run_open(path) == 0, "open exits with 0");
	CHECK(fixture_wait_result(dir, 60), "the application ran (open)");

	// A file that is not of type 'APPL' is no application.
	CHECK(fixture_make(dir, "Not Application", argv[1], argv[2], "TEXT", 0) == 0, "make the text file");
	snprintf(path, sizeof(path), "%s/Not Application", dir);
	CFURLRef text = file_url(path);
	fixture_clear_result(dir);
	status = LSOpenCFURLRef(text, NULL);
	CHECK(status == kLSApplicationNotFoundErr, "a file of type TEXT is not launched");
	CHECK(fixture_no_result(dir, 2), "a file of type TEXT does not run");
	CHECK(LSCopyItemInfoForURL(text, kLSRequestBasicFlagsOnly, &info) == noErr && !(info.flags & kLSItemInfoIsApplication),
		"a file of type TEXT is not reported as an application");
	CFRelease(text);

	// Type 'APPL' without anything to run is no application either.
	CHECK(fixture_make(dir, "No Code", argv[1], argv[2], "APPL", 1) == 0, "make the file without resources");
	snprintf(path, sizeof(path), "%s/No Code", dir);
	CFURLRef nocode = file_url(path);
	status = LSOpenCFURLRef(nocode, NULL);
	CHECK(status == kLSApplicationNotFoundErr, "an APPL file without code is not launched");
	CFRelease(nocode);

	CFRelease(url);
	if (fixture_failures == 0)
		printf("PASS: launchservices-open-classic-application\n");
	return fixture_failures == 0 ? 0 : 1;
}
