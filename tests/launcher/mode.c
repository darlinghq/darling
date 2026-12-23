// Copyright (C) 2026 Lubos Dolezel
//
// Host-side test of the launcher's mode selection, install prefix and user name rules
// (src/startup/launcher-mode.c) and of the process tree walk (src/startup/launcher-server.c).
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <fcntl.h>
#include <sched.h>
#include <signal.h>
#include <stdbool.h>
#include <sys/stat.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include "launcher-mode.h"
#include "launcher-server.h"

// as launcher-mode.c has it; the build also runs this test with another directory
#ifndef LAUNCHER_BINDIR
#define LAUNCHER_BINDIR "bin"
#endif

static int g_failures = 0;

#define CHECK(cond) do { \
		if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } \
	} while (0)

static void testPrivilege(void)
{
	// the setuid launcher run by a user (AT_SECURE and euid 0), or root itself
	CHECK(launcherClassifyPrivilege(true, true, true) == LAUNCHER_PRIVILEGED);
	CHECK(launcherClassifyPrivilege(true, false, true) == LAUNCHER_PRIVILEGED);
	CHECK(launcherClassifyPrivilege(true, false, false) == LAUNCHER_PRIVILEGED);
	CHECK(launcherClassifyPrivilege(true, true, false) == LAUNCHER_PRIVILEGED);
	// an ordinary user's process
	CHECK(launcherClassifyPrivilege(false, false, false) == LAUNCHER_UNPRIVILEGED);
	// a secure exec without euid 0 (set-group-ID, file capabilities) is never an unprivileged mode
	CHECK(launcherClassifyPrivilege(false, true, false) == LAUNCHER_PRIVILEGED_NOT_ROOT);
	CHECK(launcherClassifyPrivilege(false, true, true) == LAUNCHER_PRIVILEGED_NOT_ROOT);
	// nor are capabilities without euid 0 (ambient ones, say)
	CHECK(launcherClassifyPrivilege(false, false, true) == LAUNCHER_PRIVILEGED_NOT_ROOT);
}

static void testSelect(void)
{
	// a privileged launcher is in the root mode whatever the environment says
	CHECK(launcherSelectMode(true, NULL, NULL, false) == LAUNCHER_MODE_ROOT);
	CHECK(launcherSelectMode(true, "1", NULL, false) == LAUNCHER_MODE_ROOT);
	CHECK(launcherSelectMode(true, "1", "1", true) == LAUNCHER_MODE_ROOT);
	CHECK(launcherSelectMode(true, NULL, "1", true) == LAUNCHER_MODE_ROOT);

	CHECK(launcherSelectMode(false, "1", NULL, false) == LAUNCHER_MODE_NONROOT);
	CHECK(launcherSelectMode(false, "true", NULL, false) == LAUNCHER_MODE_NONROOT);
	CHECK(launcherSelectMode(false, "T", NULL, false) == LAUNCHER_MODE_NONROOT);
	CHECK(launcherSelectMode(false, NULL, "1", false) == LAUNCHER_MODE_ROOTLESS);
	CHECK(launcherSelectMode(false, "1", "1", false) == LAUNCHER_MODE_NONROOT);
	CHECK(launcherSelectMode(false, "0", "1", false) == LAUNCHER_MODE_ROOTLESS);
	CHECK(launcherSelectMode(false, "", "", false) == LAUNCHER_MODE_NONE);
	CHECK(launcherSelectMode(false, "0", "no", false) == LAUNCHER_MODE_NONE);
	CHECK(launcherSelectMode(false, NULL, NULL, false) == LAUNCHER_MODE_NONE);
	CHECK(launcherSelectMode(false, NULL, NULL, true) == LAUNCHER_MODE_NONROOT);
	CHECK(launcherSelectMode(false, NULL, "1", true) == LAUNCHER_MODE_ROOTLESS);
}

static void testPrefix(void)
{
	char out[64];

	CHECK(launcherInstallPrefix(LAUNCHER_MODE_ROOT, "/usr/local", "/home/u/darling/" LAUNCHER_BINDIR "/darling", out, sizeof(out)) && strcmp(out, "/usr/local") == 0);
	CHECK(launcherInstallPrefix(LAUNCHER_MODE_NONROOT, "/usr/local", "/home/u/darling/" LAUNCHER_BINDIR "/darling", out, sizeof(out)) && strcmp(out, "/home/u/darling") == 0);
	CHECK(launcherInstallPrefix(LAUNCHER_MODE_ROOTLESS, "/usr/local", "/opt/d/" LAUNCHER_BINDIR "/darling", out, sizeof(out)) && strcmp(out, "/opt/d") == 0);
	CHECK(launcherInstallPrefix(LAUNCHER_MODE_NONROOT, "/usr/local", "/home/u/darling/" LAUNCHER_BINDIR "/other", out, sizeof(out)) && strcmp(out, "/usr/local") == 0);
	CHECK(launcherInstallPrefix(LAUNCHER_MODE_NONROOT, "/usr/local", "relative/" LAUNCHER_BINDIR "/darling", out, sizeof(out)) && strcmp(out, "/usr/local") == 0);
	CHECK(launcherInstallPrefix(LAUNCHER_MODE_NONROOT, "/usr/local", NULL, out, sizeof(out)) && strcmp(out, "/usr/local") == 0);
	CHECK(launcherInstallPrefix(LAUNCHER_MODE_NONROOT, "/usr/local", "/" LAUNCHER_BINDIR "/darling", out, sizeof(out)) && strcmp(out, "/usr/local") == 0);
	CHECK(!launcherInstallPrefix(LAUNCHER_MODE_NONROOT, "/usr/local", "/some/long/path/" LAUNCHER_BINDIR "/darling", out, 8));
	CHECK(!launcherInstallPrefix(LAUNCHER_MODE_ROOT, "/usr/local", NULL, out, 5));
}

static void testLoginName(void)
{
	CHECK(strcmp(launcherPickLoginName("alice", "bob", true, "carol", true, "dave"), "alice") == 0);
	CHECK(strcmp(launcherPickLoginName(NULL, "bob", true, "carol", true, "dave"), "bob") == 0);
	CHECK(strcmp(launcherPickLoginName(NULL, "bob", false, "carol", true, "dave"), "carol") == 0);
	CHECK(strcmp(launcherPickLoginName("", NULL, false, NULL, false, "dave"), "dave") == 0);
	// an environment name for another account is never taken
	CHECK(launcherPickLoginName(NULL, "root", false, "root", false, NULL) == NULL);
	CHECK(launcherPickLoginName(NULL, "", true, "", true, "") == NULL);
}

static void testDescendants(void)
{
	// parent -> child -> grandchild, and an unrelated process (this one's other child)
	int toParent[2];
	pid_t child, other, pids[16], grandchild = 0;
	int count;

	CHECK(pipe(toParent) == 0);
	child = fork();
	if (child == 0)
	{
		pid_t g = fork();

		if (g == 0)
		{
			pause();
			_exit(0);
		}
		write(toParent[1], &g, sizeof(g));
		pause();
		_exit(0);
	}
	other = fork();
	if (other == 0)
	{
		pause();
		_exit(0);
	}
	CHECK(read(toParent[0], &grandchild, sizeof(grandchild)) == sizeof(grandchild));

	count = launcherCollectDescendants("/proc", child, pids, 16);
	CHECK(count == 1 && pids[0] == grandchild);
	count = launcherCollectDescendants("/proc", getpid(), pids, 16);
	CHECK(count >= 3);
	{
		bool hasChild = false, hasGrandchild = false, hasOther = false;

		for (int i = 0; i < count; i++)
		{
			hasChild |= pids[i] == child;
			hasGrandchild |= pids[i] == grandchild;
			hasOther |= pids[i] == other;
		}
		CHECK(hasChild && hasGrandchild && hasOther);
	}
	CHECK(launcherCollectDescendants("/proc", getpid(), pids, 1) == 1);
	CHECK(launcherCollectDescendants("/proc", other, pids, 16) == 0);
	CHECK(launcherCollectDescendants("/nonexistent-proc", 1, pids, 16) == -1);

	// a failed fork() is -1, which kill() takes as every process of the user
	if (grandchild > 1)
		kill(grandchild, SIGKILL);
	if (child > 1)
	{
		kill(child, SIGKILL);
		waitpid(child, NULL, 0);
	}
	if (other > 1)
	{
		kill(other, SIGKILL);
		waitpid(other, NULL, 0);
	}
}

static void writeFile(const char* dir, const char* name, const char* text)
{
	char path[256];
	FILE* file;

	snprintf(path, sizeof(path), "%s/%s", dir, name);
	file = fopen(path, "w");
	CHECK(file != NULL);
	if (file != NULL)
	{
		fputs(text, file);
		fclose(file);
	}
}

static void makeDir(const char* dir, const char* name)
{
	char path[256];

	snprintf(path, sizeof(path), "%s/%s", dir, name);
	CHECK(mkdir(path, 0700) == 0);
}

static void removeEntry(const char* dir, const char* name)
{
	char path[256];

	snprintf(path, sizeof(path), "%s/%s", dir, name);
	CHECK(remove(path) == 0);
}

// A made-up process list, as a kernel without CONFIG_PROC_CHILDREN shows it: only the stat files.
static void testFirstChildWithoutChildrenFile(void)
{
	// pid, name, state, parent, start time
	static const struct { const char* pid; const char* stat; } processes[] = {
		{ "100", "100 (darlingserver) S 1 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 500 0\n" },
		{ "101", "101 (later) S 100 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 900 0\n" },
		// the oldest child, with a name that has spaces and parentheses
		{ "102", "102 (la) un (chd) S 100 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 600 0\n" },
		// an older child that has exited
		{ "103", "103 (gone) Z 100 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 550 0\n" },
		// a grandchild older than every child
		{ "104", "104 (grandchild) S 102 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 10 0\n" },
	};
	enum { COUNT = sizeof(processes) / sizeof(processes[0]) };
	char proc[] = "/tmp/launcher-proc-XXXXXX";
	char name[64];
	pid_t pid = 0;

	CHECK(mkdtemp(proc) != NULL);
	for (int i = 0; i < COUNT; i++)
	{
		makeDir(proc, processes[i].pid);
		snprintf(name, sizeof(name), "%s/stat", processes[i].pid);
		writeFile(proc, name, processes[i].stat);
	}

	CHECK(launcherFindFirstChild(proc, 100, &pid) == 1 && pid == 102);
	CHECK(launcherFindFirstChild(proc, 104, &pid) == 0 && pid == 0);

	// where the kernel has the file, it decides
	makeDir(proc, "100/task");
	makeDir(proc, "100/task/100");
	writeFile(proc, "100/task/100/children", "101 102 ");
	CHECK(launcherFindFirstChild(proc, 100, &pid) == 1 && pid == 101);

	CHECK(launcherFindFirstChild("/nonexistent-proc", 100, &pid) == -1);

	removeEntry(proc, "100/task/100/children");
	removeEntry(proc, "100/task/100");
	removeEntry(proc, "100/task");
	for (int i = 0; i < COUNT; i++)
	{
		snprintf(name, sizeof(name), "%s/stat", processes[i].pid);
		removeEntry(proc, name);
		removeEntry(proc, processes[i].pid);
	}
	CHECK(remove(proc) == 0);
}

static void testFirstChild(void)
{
	pid_t first, second, found = 0;

	first = fork();
	if (first == 0)
	{
		pause();
		_exit(0);
	}
	// start times are counted in clock ticks
	usleep(50000);
	second = fork();
	if (second == 0)
	{
		pause();
		_exit(0);
	}
	CHECK(launcherFindFirstChild("/proc", getpid(), &found) == 1 && found == first);

	kill(first, SIGKILL);
	kill(second, SIGKILL);
	waitpid(first, NULL, 0);
	waitpid(second, NULL, 0);
}

static int openProc(pid_t pid)
{
	char path[32];

	snprintf(path, sizeof(path), "/proc/%d", (int) pid);
	return open(path, O_PATH | O_DIRECTORY | O_CLOEXEC);
}

// The mode of a running container is judged from its namespaces: here the "server" is this process (same
// namespaces as the launcher: the non-root layout) and, where the host allows it, a child in a user
// namespace of its own (the rootless layout).
static void testServerMode(void)
{
	struct stat userNs, mntNs;
	int self = openProc(getpid());
	int ready[2], done[2];
	pid_t child;
	char c;

	CHECK(self >= 0);
	CHECK(stat("/proc/self/ns/user", &userNs) == 0 && stat("/proc/self/ns/mnt", &mntNs) == 0);

	CHECK(launcherServerRunsInMode(self, LAUNCHER_MODE_NONROOT, &userNs, &mntNs) == 1);
	CHECK(launcherServerRunsInMode(self, LAUNCHER_MODE_ROOTLESS, &userNs, &mntNs) == 0);
	// the root mode is not examined
	CHECK(launcherServerRunsInMode(self, LAUNCHER_MODE_ROOT, &userNs, &mntNs) == 1);
	// a process that is gone cannot be examined
	{
		pid_t gone = fork();

		if (gone == 0)
			_exit(0);
		int fd = openProc(gone);
		waitpid(gone, NULL, 0);
		if (fd >= 0)
		{
			CHECK(launcherServerRunsInMode(fd, LAUNCHER_MODE_NONROOT, &userNs, &mntNs) == -1);
			close(fd);
		}
	}
	close(self);

	CHECK(pipe(ready) == 0 && pipe(done) == 0);
	child = fork();
	if (child == 0)
	{
		c = unshare(CLONE_NEWUSER | CLONE_NEWNS) == 0 ? 'y' : 'n';
		write(ready[1], &c, 1);
		read(done[0], &c, 1);
		_exit(0);
	}
	CHECK(read(ready[0], &c, 1) == 1);
	if (c == 'y')
	{
		int fd = openProc(child);

		CHECK(fd >= 0);
		CHECK(launcherServerRunsInMode(fd, LAUNCHER_MODE_ROOTLESS, &userNs, &mntNs) == 1);
		CHECK(launcherServerRunsInMode(fd, LAUNCHER_MODE_NONROOT, &userNs, &mntNs) == 0);
		close(fd);
	}
	else
		printf("skipped the user namespace checks: unshare(CLONE_NEWUSER) is not allowed here\n");
	write(done[1], "x", 1);
	waitpid(child, NULL, 0);
}

static void testNextFsMode(void)
{
	// none recorded is the kernel's overlayfs: fuse-overlayfs next where it runs, else the copy
	CHECK(strcmp(launcherNextFsMode(NULL, true), "fuse-overlayfs") == 0);
	CHECK(strcmp(launcherNextFsMode(NULL, false), "copy") == 0);
	CHECK(strcmp(launcherNextFsMode("overlayfs", true), "fuse-overlayfs") == 0);
	CHECK(strcmp(launcherNextFsMode("overlayfs", false), "copy") == 0);
	CHECK(strcmp(launcherNextFsMode("bogus", false), "copy") == 0);
	CHECK(strcmp(launcherNextFsMode("fuse-overlayfs", true), "copy") == 0);
	// nothing after the copy, so a failing copy cannot loop
	CHECK(launcherNextFsMode("copy", true) == NULL);
	CHECK(launcherNextFsMode("copy", false) == NULL);
}

// The setting rule `darling status` reports the reason with, and that the mode selection uses.
static void testSettingEnabled(void)
{
	CHECK(launcherSettingEnabled("1"));
	CHECK(launcherSettingEnabled("true"));
	CHECK(launcherSettingEnabled("True"));
	CHECK(!launcherSettingEnabled("0"));
	CHECK(!launcherSettingEnabled(""));
	CHECK(!launcherSettingEnabled(NULL));
	CHECK(launcherSelectMode(false, "1", "1", false) == LAUNCHER_MODE_NONROOT);
	CHECK(launcherSelectMode(false, "0", "1", false) == LAUNCHER_MODE_ROOTLESS);
	CHECK(launcherSelectMode(false, "nonsense", "nonsense", true) == LAUNCHER_MODE_NONROOT);
}

int main(void)
{
	testPrivilege();
	testSelect();
	testPrefix();
	testLoginName();
	testNextFsMode();
	testDescendants();
	testFirstChild();
	testFirstChildWithoutChildrenFile();
	testServerMode();
	testSettingEnabled();
	if (g_failures == 0)
		printf("all passed\n");
	return g_failures != 0;
}
