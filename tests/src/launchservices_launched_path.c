// Copyright (C) 2026 Darling Developers
//
// An application opened through LaunchServices is a launchd job, and launchd gives a job a PATH of
// /usr/bin:/bin:/usr/sbin:/sbin unless the job sets its own. The application here is a shell script
// that looks up and runs mv, the way application launchers and wrapper scripts do.
#include <CoreServices/CoreServices.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static const char* const script =
	"#!/bin/sh\n"
	"d=\"$(dirname \"$0\")/../..\"\n"
	"echo \"$PATH\" > \"$d/path.out\"\n"
	"echo x > \"$d/mv.src\"\n"
	"mv -f \"$d/mv.src\" \"$d/mv.dst\"\n"
	"echo $? > \"$d/mv.rc\"\n";

static bool writeFile(const char* path, const char* contents, mode_t mode)
{
	FILE* f = fopen(path, "w");
	if (!f)
		return false;
	fputs(contents, f);
	if (fclose(f) != 0)
		return false;
	return chmod(path, mode) == 0;
}

static bool waitFor(const char* path)
{
	for (int i = 0; i < 200; i++)
	{
		struct stat st;
		if (stat(path, &st) == 0 && st.st_size > 0)
			return true;
		usleep(50000);
	}
	return false;
}

int main(void)
{
	char tmp[] = "/tmp/lslaunchpath.XXXXXX";
	if (!mkdtemp(tmp))
		return 1;

	char bundle[PATH_MAX], contents[PATH_MAX], macos[PATH_MAX], exec[PATH_MAX], plist[PATH_MAX];
	char pathOut[PATH_MAX], mvRc[PATH_MAX], mvDst[PATH_MAX];
	snprintf(bundle, sizeof(bundle), "%s/Probe.app", tmp);
	snprintf(contents, sizeof(contents), "%s/Contents", bundle);
	snprintf(macos, sizeof(macos), "%s/MacOS", contents);
	snprintf(exec, sizeof(exec), "%s/probe", macos);
	snprintf(plist, sizeof(plist), "%s/Info.plist", contents);
	// The script writes next to the bundle's Contents directory, which is bundle/Contents/MacOS/../..
	snprintf(pathOut, sizeof(pathOut), "%s/path.out", bundle);
	snprintf(mvRc, sizeof(mvRc), "%s/mv.rc", bundle);
	snprintf(mvDst, sizeof(mvDst), "%s/mv.dst", bundle);

	CHECK(mkdir(bundle, 0755) == 0);
	CHECK(mkdir(contents, 0755) == 0);
	CHECK(mkdir(macos, 0755) == 0);
	CHECK(writeFile(plist,
		"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
		"<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"
		"<plist version=\"1.0\">\n<dict>\n"
		"\t<key>CFBundleExecutable</key>\n\t<string>probe</string>\n"
		"\t<key>CFBundleIdentifier</key>\n\t<string>org.darlinghq.tests.launched-path</string>\n"
		"\t<key>CFBundlePackageType</key>\n\t<string>APPL</string>\n"
		"</dict>\n</plist>\n", 0644));
	CHECK(writeFile(exec, script, 0755));

	CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8*) bundle, strlen(bundle), true);
	CHECK(LSOpenCFURLRef(url, NULL) == noErr);
	CFRelease(url);

	CHECK(waitFor(pathOut));
	CHECK(waitFor(mvRc));

	char path[PATH_MAX] = "";
	FILE* f = fopen(pathOut, "r");
	if (f)
	{
		if (fgets(path, sizeof(path), f) == NULL)
			path[0] = 0;
		fclose(f);
	}
	path[strcspn(path, "\n")] = 0;
	printf("launched application PATH: %s\n", path);

	CHECK(strcmp(path, "/usr/bin:/bin:/usr/sbin:/sbin") == 0);

	char rc[16] = "";
	f = fopen(mvRc, "r");
	if (f)
	{
		if (fgets(rc, sizeof(rc), f) == NULL)
			rc[0] = 0;
		fclose(f);
	}
	printf("mv exit status: %s", rc);
	CHECK(atoi(rc) == 0 && rc[0] == '0');
	CHECK(access(mvDst, F_OK) == 0);

	unlink(mvDst);
	unlink(mvRc);
	unlink(pathOut);
	unlink(exec);
	unlink(plist);
	rmdir(macos);
	rmdir(contents);
	rmdir(bundle);
	rmdir(tmp);

	if (g_failures == 0)
		puts("PASS");
	return g_failures != 0;
}
