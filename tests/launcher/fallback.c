// Copyright (C) 2026 Lubos Dolezel
//
// Which filesystem mode follows a prefix that could not be assembled: chooseFsMode() of
// src/startup/darling.c (cut out by extract-fallback.sh) and launcherPrefixWasUsed().

#include <ftw.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "launcher-mode.h"

#define FSMODE_FILE "/.darling-fsmode"

static const char* prefix;
static bool g_prefixWasUsed;
static int terminal;
static int records;
static bool fuse;
static const char* recordedMode;
static char output[4096];

static bool commandInPath(const char* name)
{
	(void) name;
	return fuse;
}

static bool readFsMode(char* out, size_t size)
{
	if (recordedMode != NULL)
		snprintf(out, size, "%s", recordedMode);
	return recordedMode != NULL;
}

static bool recordFsMode(const char* mode)
{
	return write(records, mode, strlen(mode)) == (ssize_t) strlen(mode);
}

#define isatty(fd) terminal
#define access(path, mode) 0
#include "fallback.inc"
#undef access
#undef isatty

static int fails;
#define CHECK(c, what) do { int ok_ = (c); printf("%s %s\n", ok_ ? "PASS" : "FAIL", what); if (!ok_) fails++; } while (0)

// Runs chooseFsMode() in a child. Returns its exit status (0 if it asked for another try) and the
// mode it recorded, "" for none. What it printed is left in output.
static int choose(const char* path, int tty, const char* answer, char recorded[32])
{
	int out[2], in[2], err[2], status;
	ssize_t length;
	pid_t pid;

	fflush(stdout);
	// the answer fits in the pipe, and is written while both ends are open
	if (pipe(out) != 0 || pipe(in) != 0 || pipe(err) != 0 || write(in[1], answer, strlen(answer)) != (ssize_t) strlen(answer)
		|| (pid = fork()) < 0)
		exit(2);
	if (pid == 0)
	{
		dup2(in[0], STDIN_FILENO);
		dup2(err[1], STDERR_FILENO);
		close(in[1]);
		close(out[0]);
		unsetenv("DARLING_NOOVERLAYFS");
		records = out[1];
		terminal = tty;
		prefix = path;
		g_prefixWasUsed = launcherPrefixWasUsed(path);
		_exit(chooseFsMode() == 1 ? 0 : 3);
	}
	close(out[1]);
	close(in[0]);
	close(in[1]);
	close(err[1]);
	if (waitpid(pid, &status, 0) != pid)
		exit(2);
	length = read(out[0], recorded, 31);
	recorded[length > 0 ? length : 0] = '\0';
	close(out[0]);
	length = read(err[0], output, sizeof(output) - 1);
	output[length > 0 ? length : 0] = '\0';
	close(err[0]);
	return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

static char root[256];

static int removeEntry(const char* path, const struct stat* st, int type, struct FTW* ftw)
{
	(void) st;
	(void) type;
	(void) ftw;
	return remove(path);
}

static const char* at(const char* name)
{
	static char paths[4][512];
	static int next;
	char* path = paths[next = (next + 1) % 4];

	snprintf(path, sizeof(paths[0]), "%s/%s", root, name);
	return path;
}

static void makeDir(const char* name)
{
	if (mkdir(at(name), 0700) != 0)
		exit(2);
}

static void makeFile(const char* name)
{
	FILE* file = fopen(at(name), "w");

	if (file == NULL || fclose(file) != 0)
		exit(2);
}

static void makePrefix(const char* name)
{
	static const char* const parts[] = { "", "/private", "/private/var", "/private/var/log" };
	char path[64];

	for (size_t i = 0; i < sizeof(parts) / sizeof(parts[0]); i++)
	{
		snprintf(path, sizeof(path), "%s%s", name, parts[i]);
		makeDir(path);
	}
}

int main(void)
{
	char recorded[32];

	const char* tmp = getenv("TMPDIR");

	snprintf(root, sizeof(root), "%s/darling-fallback-XXXXXX", tmp != NULL ? tmp : "/tmp");
	if (mkdtemp(root) == NULL)
		return 2;

	makePrefix("new");
	CHECK(!launcherPrefixWasUsed(at("new")), "a new prefix was not used");
	makeDir("new.workdir");
	makeDir("new.workdir/private");
	CHECK(!launcherPrefixWasUsed(at("new")), "a work directory left by a failed start does not make it used");

	makePrefix("logged");
	makeFile("logged/private/var/log/dserver.log");
	CHECK(launcherPrefixWasUsed(at("logged")), "the server's log: used");

	if (geteuid() != 0)
	{
		makePrefix("closed");
		chmod(at("closed/private/var/log"), 0);
		CHECK(launcherPrefixWasUsed(at("closed")), "a log that cannot be looked for: taken as used");
		chmod(at("closed/private/var/log"), 0700);
	}

	CHECK(choose(at("new"), 0, "", recorded) == 0 && strcmp(recorded, "copy") == 0,
		"new prefix with a leftover work directory, no terminal: falls back to copy");
	CHECK(choose(at("new"), 1, "3\n", recorded) == 0 && strcmp(recorded, "copy") == 0 && !strstr(output, "cannot be undone"),
		"new prefix, terminal: the chosen mode is recorded, without a warning");

	CHECK(choose(at("logged"), 0, "", recorded) == 1 && recorded[0] == '\0' && strstr(output, "cannot be undone"),
		"used prefix without fuse-overlayfs: stops, records nothing, says what copy would do");
	fuse = true;
	CHECK(choose(at("logged"), 0, "", recorded) == 0 && strcmp(recorded, "fuse-overlayfs") == 0,
		"used prefix with fuse-overlayfs: switched to it");
	recordedMode = "fuse-overlayfs";
	CHECK(choose(at("logged"), 0, "", recorded) == 1 && recorded[0] == '\0',
		"used prefix on which fuse-overlayfs failed: stops, records nothing");
	CHECK(choose(at("new"), 0, "", recorded) == 0 && strcmp(recorded, "copy") == 0,
		"new prefix on which fuse-overlayfs failed: falls back to copy");
	recordedMode = NULL;

	const char* warning;
	CHECK(choose(at("logged"), 1, "3\n", recorded) == 0 && strcmp(recorded, "copy") == 0
		&& (warning = strstr(output, "cannot be undone")) != NULL && strstr(warning, "Choice [1-3]"),
		"used prefix, terminal: copy can be chosen, after a warning");
	CHECK(choose(at("logged"), 1, "2\n", recorded) == 0 && strcmp(recorded, "fuse-overlayfs") == 0,
		"used prefix, terminal: fuse-overlayfs can be chosen");

	if (fails)
		printf("the prefixes are in %s\n", root);
	else
		nftw(root, removeEntry, 8, FTW_DEPTH | FTW_PHYS);
	return fails ? 1 : 0;
}
