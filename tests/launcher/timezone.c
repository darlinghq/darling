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

static void relink(const char* target, const char* path)
{
	unlink(path);
	CHECK(symlink(target, path) == 0);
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

	const char* const link = "prefix/localtime";
	const char* const record = "prefix/record";
	#define ZONE(name) "/var/db/timezone/zoneinfo/" name
	#define LAYOUT "/Volumes/SystemRoot/etc/localtime"
	struct stat before, after;
	mkdir("prefix", 0755);

	// follows the host, from no link and from the layout's
	CHECK(launcherSetLocaltimeLink(link, record, NULL) == 0);
	CHECK(points(link, LAYOUT));
	CHECK(launcherSetLocaltimeLink(link, record, "Europe/Prague") == 0);
	CHECK(points(link, ZONE("Europe/Prague")));
	lstat(link, &before);
	CHECK(launcherSetLocaltimeLink(link, record, "Europe/Prague") == 0);
	lstat(link, &after);
	CHECK(before.st_ino == after.st_ino); // not made anew
	CHECK(launcherSetLocaltimeLink(link, record, "Europe/London") == 0);
	CHECK(points(link, ZONE("Europe/London")));
	CHECK(launcherSetLocaltimeLink(link, record, NULL) == 0);
	CHECK(points(link, LAYOUT));
	unlink(record);
	CHECK(launcherSetLocaltimeLink(link, record, "Europe/Prague") == 0); // a prefix from before the record
	CHECK(points(link, ZONE("Europe/Prague")));

	// a zone set in the prefix stays, whatever the host does
	relink(ZONE("Asia/Tokyo"), link);
	CHECK(launcherSetLocaltimeLink(link, record, "Europe/Prague") == 0);
	CHECK(points(link, ZONE("Asia/Tokyo")));
	CHECK(launcherSetLocaltimeLink(link, record, "Europe/London") == 0);
	CHECK(points(link, ZONE("Asia/Tokyo")));
	CHECK(launcherSetLocaltimeLink(link, record, NULL) == 0);
	CHECK(points(link, ZONE("Asia/Tokyo")));
	// also one the launcher had written before the user's
	relink(ZONE("Europe/Prague"), link);
	CHECK(launcherSetLocaltimeLink(link, record, "Europe/London") == 0);
	CHECK(points(link, ZONE("Europe/Prague")));
	// and one that is the host's for a while
	CHECK(launcherSetLocaltimeLink(link, record, "Europe/Prague") == 0);
	CHECK(launcherSetLocaltimeLink(link, record, "Europe/London") == 0);
	CHECK(points(link, ZONE("Europe/Prague")));
	// the beginning of the recorded name is another zone
	relink(LAYOUT, link);
	CHECK(launcherSetLocaltimeLink(link, record, "Etc/GMT+1") == 0);
	relink(ZONE("Etc/GMT"), link);
	CHECK(launcherSetLocaltimeLink(link, record, "Europe/London") == 0);
	CHECK(points(link, ZONE("Etc/GMT")));
	// the layout's link, or none, hands the choice back to the host
	relink(LAYOUT, link);
	CHECK(launcherSetLocaltimeLink(link, record, "Europe/London") == 0);
	CHECK(points(link, ZONE("Europe/London")));
	unlink(link);
	CHECK(launcherSetLocaltimeLink(link, record, "Europe/Prague") == 0);
	CHECK(points(link, ZONE("Europe/Prague")));
	CHECK(launcherSetLocaltimeLink(link, record, "Europe/London") == 0);
	CHECK(points(link, ZONE("Europe/London")));

	// a file is left alone
	unlink(link);
	touch(link);
	CHECK(launcherSetLocaltimeLink(link, record, "Europe/Prague") == 0);
	CHECK(lstat(link, &after) == 0 && S_ISREG(after.st_mode));

	// without a record nothing is written, or the link would count as the user's later
	relink(LAYOUT, link);
	CHECK(launcherSetLocaltimeLink(link, "missing/record", "Europe/Prague") == -1 && errno == ENOENT);
	CHECK(points(link, LAYOUT));
	unlink(record);
	CHECK(launcherSetLocaltimeLink("missing/localtime", record, "Europe/Prague") == -1 && errno == ENOENT);
	CHECK(lstat(record, &after) != 0 && errno == ENOENT);
	CHECK(access("prefix/localtime.darling-new", F_OK) != 0 && errno == ENOENT);

	free(zones);
	snprintf(target, sizeof(target), "rm -r '%s'", root);
	CHECK(chdir("/") == 0 && system(target) == 0);
	if (!failures)
		puts("PASS");
	return failures != 0;
}
