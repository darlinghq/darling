// Copyright (C) 2027 Lubos Dolezel
//
// Lookups of an application by its bundle identifier while the registry is being set up or is locked. Such a lookup
// waits and answers; it does not report that there is no such application. Run by launchservices-first-start.sh:
//   launchservices_first_lookups parallel   several processes look up at once
//   launchservices_first_lookups locked     with launchservicesd not loaded: a lookup while the registry is locked
//   launchservices_first_lookups lookup     one process of the above

#include <CoreServices/CoreServices.h>
#include <spawn.h>
#include <sqlite3.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

extern char **environ;

static double now(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec + t.tv_nsec / 1e9;
}

// TextEdit is installed by Darling, so it is there once the registry is complete.
static int lookup(void)
{
	CFErrorRef error = NULL;
	OSStatus status;
	CFArrayRef urls = LSCopyApplicationURLsForBundleIdentifier(CFSTR("com.apple.TextEdit"), &error);
	int failures = 0;

	if (urls == NULL || CFArrayGetCount(urls) == 0)
	{
		printf("FAIL no URLs for com.apple.TextEdit\n");
		failures = 1;
	}
	if (urls != NULL && error != NULL)
	{
		printf("FAIL an error is returned with the URLs\n");
		failures = 1;
	}
	status = LSFindApplicationForInfo(kLSUnknownCreator, CFSTR("com.apple.TextEdit"), NULL, NULL, NULL);
	if (status != noErr)
	{
		printf("FAIL LSFindApplicationForInfo: %d\n", (int) status);
		failures = 1;
	}
	error = NULL;
	urls = LSCopyApplicationURLsForBundleIdentifier(CFSTR("org.darlinghq.tests.none"), &error);
	if (urls != NULL || error == NULL || CFErrorGetCode(error) != kLSApplicationNotFoundErr)
	{
		printf("FAIL an identifier nothing has is not reported as not found\n");
		failures = 1;
	}
	return failures;
}

static pid_t spawn_lookup(const char *self)
{
	char *arguments[] = {(char *) self, "lookup", NULL};
	pid_t pid;

	return posix_spawn(&pid, self, NULL, NULL, arguments, environ) == 0 ? pid : -1;
}

static int wait_lookup(pid_t pid)
{
	int status;

	return pid > 0 && waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0 ? 0 : 1;
}

static int parallel(const char *self)
{
	pid_t pids[8];
	int failures = 0;

	for (int i = 0; i < 8; i++)
		pids[i] = spawn_lookup(self);
	for (int i = 0; i < 8; i++)
		failures |= wait_lookup(pids[i]);
	return failures;
}

static int sql(sqlite3 *db, const char *statement)
{
	if (sqlite3_exec(db, statement, NULL, NULL, NULL) == SQLITE_OK)
		return 0;
	printf("FAIL %s: %s\n", statement, sqlite3_errmsg(db));
	return 1;
}

// Readers of a registry with a write-ahead log are not blocked by a writer, so the log is turned off to hold them
// off, as a writer does while it turns the log on in a new registry.
static int locked(const char *self)
{
	sqlite3 *db;
	double start;
	pid_t pid;
	int failures;

	if (sqlite3_open("/private/var/db/launchservices.db", &db) != SQLITE_OK || sql(db, "PRAGMA journal_mode=DELETE")
			|| sql(db, "BEGIN EXCLUSIVE"))
		return 1;
	start = now();
	pid = spawn_lookup(self);
	sleep(6);
	failures = sql(db, "COMMIT");
	failures |= wait_lookup(pid);
	// Not for ever either
	if (now() - start > 30)
	{
		printf("FAIL the lookup took %.0f s\n", now() - start);
		failures = 1;
	}
	failures |= sql(db, "PRAGMA journal_mode=WAL");
	sqlite3_close(db);
	return failures;
}

int main(int argc, char **argv)
{
	setvbuf(stdout, NULL, _IOLBF, 0);
	if (argc == 2 && strcmp(argv[1], "lookup") == 0)
		return lookup();
	if (argc == 2 && strcmp(argv[1], "parallel") == 0)
		return parallel(argv[0]);
	if (argc == 2 && strcmp(argv[1], "locked") == 0)
		return locked(argv[0]);
	fprintf(stderr, "usage: %s parallel|locked|lookup\n", argv[0]);
	return 2;
}
