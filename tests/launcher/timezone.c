// Copyright (C) 2026 Lubos Dolezel
// Which time zone the launcher takes from the host's localtime link, and the link it makes in a prefix.
#include "launcher-timezone.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int failures;
#define CHECK(condition) do { if (!(condition)) { printf("FAIL line %d: %s\n", __LINE__, #condition); failures++; } } while (0)

static void touch(const char* path)
{
	FILE* f = fopen(path, "w");
	fputs("TZif", f);
	fclose(f);
}

static bool is(const char* link, const char* zones, const char* expected)
{
	char name[256] = "?";
	const bool found = launcherTimeZoneName(link, zones, name, sizeof(name));
	return expected ? found && strcmp(name, expected) == 0 : !found;
}

static bool points(const char* path, const char* expected)
{
	char target[512];
	const ssize_t length = readlink(path, target, sizeof(target) - 1);
	target[length > 0 ? length : 0] = 0;
	return strcmp(target, expected) == 0;
}

int main(void)
{
	char root[] = "/tmp/launcher-timezone.XXXXXX", target[512], small[8];
	if (!mkdtemp(root) || chdir(root) != 0)
		return 1;
	snprintf(target, sizeof(target), "%s/zoneinfo", root);
	mkdir("zoneinfo", 0755);
	mkdir("zoneinfo/Europe", 0755);
	mkdir("zoneinfo/America", 0755);
	mkdir("zoneinfo/America/Argentina", 0755);
	mkdir("etc", 0755);
	touch("zoneinfo/Europe/Prague");
	touch("zoneinfo/America/Argentina/Ushuaia");
	symlink("Prague", "zoneinfo/Europe/Bratislava");
	touch("etc/copy");
	char* const zones = strdup(target);

	symlink("../zoneinfo/Europe/Prague", "etc/relative");
	CHECK(is("etc/relative", zones, "Europe/Prague"));
	snprintf(target, sizeof(target), "%s/etc/relative", root);
	CHECK(is(target, zones, "Europe/Prague"));
	snprintf(target, sizeof(target), "%s/America/Argentina/Ushuaia", zones);
	symlink(target, "etc/absolute");
	CHECK(is("etc/absolute", zones, "America/Argentina/Ushuaia"));
	symlink("absolute", "etc/chain");
	CHECK(is("etc/chain", zones, "America/Argentina/Ushuaia"));
	// the zone the user chose, not the one it is a link to
	symlink("../zoneinfo/Europe/Bratislava", "etc/alias");
	CHECK(is("etc/alias", zones, "Europe/Bratislava"));

	CHECK(is("etc/none", zones, NULL));
	CHECK(is("etc/copy", zones, NULL));
	symlink("copy", "etc/tocopy");
	CHECK(is("etc/tocopy", zones, NULL));
	symlink("loop", "etc/loop");
	CHECK(is("etc/loop", zones, NULL));
	symlink("../zoneinfo/Europe/Atlantis", "etc/unknown");
	CHECK(is("etc/unknown", zones, NULL));
	symlink("../zoneinfo/Europe", "etc/directory");
	CHECK(is("etc/directory", zones, NULL));
	symlink("../zoneinfo/Europe/../../etc/copy", "etc/outside");
	CHECK(is("etc/outside", zones, NULL));
	symlink("../zoneinfo/", "etc/empty");
	CHECK(is("etc/empty", zones, NULL));
	CHECK(is("etc/relative", "/nonexistent", NULL));
	CHECK(!launcherTimeZoneName("etc/relative", zones, small, sizeof(small)));

	mkdir("prefix", 0755);
	CHECK(launcherSetLocaltimeLink("prefix/localtime", NULL) == 0);
	CHECK(points("prefix/localtime", "/Volumes/SystemRoot/etc/localtime"));
	CHECK(launcherSetLocaltimeLink("prefix/localtime", "Europe/Prague") == 0);
	CHECK(points("prefix/localtime", "/var/db/timezone/zoneinfo/Europe/Prague"));
	struct stat before, after;
	lstat("prefix/localtime", &before);
	CHECK(launcherSetLocaltimeLink("prefix/localtime", "Europe/Prague") == 0);
	lstat("prefix/localtime", &after);
	CHECK(before.st_ino == after.st_ino); // not made anew
	CHECK(launcherSetLocaltimeLink("prefix/localtime", "Europe/London") == 0);
	CHECK(points("prefix/localtime", "/var/db/timezone/zoneinfo/Europe/London"));
	CHECK(launcherSetLocaltimeLink("prefix/localtime", NULL) == 0);
	CHECK(points("prefix/localtime", "/Volumes/SystemRoot/etc/localtime"));
	CHECK(access("prefix/localtime.darling-new", F_OK) != 0 && errno == ENOENT);
	// a file is left alone
	touch("prefix/file");
	CHECK(launcherSetLocaltimeLink("prefix/file", "Europe/Prague") == 0);
	CHECK(lstat("prefix/file", &after) == 0 && S_ISREG(after.st_mode));
	CHECK(launcherSetLocaltimeLink("missing/localtime", "Europe/Prague") == -1 && errno == ENOENT);

	free(zones);
	snprintf(target, sizeof(target), "rm -r '%s'", root);
	CHECK(chdir("/") == 0 && system(target) == 0);
	if (!failures)
		puts("PASS");
	return failures != 0;
}
