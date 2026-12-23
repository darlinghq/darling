/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#ifndef _LAUNCHER_SERVER_H
#define _LAUNCHER_SERVER_H

#include <stddef.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <stdbool.h>
#include "launcher-mode.h"

// Whether the process named in the prefix's pid file is a darlingserver whose
// mount namespace the launcher may join as root.
enum launcher_server_check
{
	LAUNCHER_SERVER_OK = 0,
	// The process is gone.
	LAUNCHER_SERVER_GONE,
	// Its executable is not the installed darlingserver.
	LAUNCHER_SERVER_WRONG_EXE,
	// Its mount namespace is owned by another user namespace. darlingserver
	// creates its namespace as real root, so it is owned by the launcher's.
	LAUNCHER_SERVER_FOREIGN_USERNS,
	// It is in the launcher's own mount namespace.
	LAUNCHER_SERVER_SAME_MNTNS,
	// Something could not be examined.
	LAUNCHER_SERVER_ERROR,
};

// Examines the process through procfd, a descriptor of its /proc/<pid>
// directory. Every lookup goes through that descriptor, so a pid reused after it
// was opened cannot substitute another process. exe, userNs and mntNs are the
// stat() results of the installed darlingserver binary and of the launcher's
// own user and mount namespaces.
//
// On LAUNCHER_SERVER_OK, *nsfd is an open descriptor of the checked mount
// namespace, to be passed to setns(). Otherwise it is -1.
enum launcher_server_check launcherOpenServerMountNs(int procfd, const struct stat* exe,
	const struct stat* userNs, const struct stat* mntNs, int* nsfd);

// Whether the container server examined through procfd (a descriptor of its
// /proc/<pid> directory) was started in the given unprivileged mode, judged
// from its namespaces compared with the launcher's own (userNs and mntNs, the
// stat() results of /proc/self/ns/user and /proc/self/ns/mnt):
//  - LAUNCHER_MODE_ROOTLESS: the server lives in a user namespace of its own;
//  - LAUNCHER_MODE_NONROOT: it shares the launcher's user and mount namespaces
//    (it makes none).
// A server started in the root mode (it makes a mount namespace in the
// launcher's user namespace) or in the other unprivileged mode matches
// neither. Any other mode is not examined and always matches. Returns 1 for a
// match, 0 for a mismatch, -1 with errno set when the process cannot be
// examined (errno ENOENT or ESRCH when it is gone).
int launcherServerRunsInMode(int procfd, enum launcher_mode mode,
	const struct stat* userNs, const struct stat* mntNs);

// The rootless counterpart of launcherOpenServerMountNs(): the container's namespaces are the user
// namespace the rootless launcher made (a child of the launcher's own, owned by the launcher's
// effective uid) and a mount namespace of it. On LAUNCHER_SERVER_OK, *userfd and *mntfd are open
// descriptors of the checked namespaces, to be joined in that order with setns(). Otherwise both are -1.
enum launcher_server_check launcherOpenRootlessNamespaces(int procfd, const struct stat* exe,
	const struct stat* userNs, const struct stat* mntNs, int* userfd, int* mntfd);

// Whether a live process from the installed darlingserver executable was
// started for this exact prefix by the invoking uid. Returns 1 with *pid set
// when found, 0 when absent, and -1 if the process list could not be checked.
// procPath is normally /proc and is injectable for host-side tests.
int launcherFindPrefixServer(const char* procPath, const char* prefix, uid_t uid,
	const char* serverPath, pid_t* pid);

// Like launcherFindPrefixServer(), for a darlingserver whose prefix, however it was spelt, has the
// work directory ("<prefix>.workdir", not followed if a link) that workdir describes.
int launcherFindWorkdirServer(const char* procPath, const struct stat* workdir, uid_t uid,
	const char* serverPath, pid_t* pid);

// Whether a Linux status file describes a process that is the first process
// (pid 1) of a pid namespace below the one the status was read in, that is,
// its NSpid line has more than one entry and the last is 1.
bool launcherStatusIsNamespaceInit(const char* status, size_t length);

// Whether the NUL-separated environment block of /proc/PID/environ holds the
// variable `name` with exactly the value `value`.
bool launcherEnvironmentHas(const char* environ, size_t length, const char* name, const char* value);

// Looks for a container whose darlingserver is gone: the first process of a pid
// namespace, run from the installed mldr by the invoking uid, whose
// environment names the prefix's server socket. Returns 1 with *pid set when
// found, 0 when absent, and -1 if the process list could not be checked.
// procPath is normally /proc and is injectable for host-side tests.
int launcherFindOrphanedInit(const char* procPath, const char* prefix, uid_t uid,
	const char* mldrPath, pid_t* pid);

// The counterpart for the non-root mode, where a container has no pid namespace and so no first
// process to end: the processes a dead darlingserver left behind. Each is run from the installed
// mldr by the invoking uid, names the prefix's server socket in its environment and shares the
// launcher's mount namespace.
//
// With openHandle (pidfd_open), pins each such process, looks at it again and fills handles, up to
// max of them; without (NULL), only counts them all. Returns their number. When any darlingserver
// names the prefix (by its path, its directory or its work directory) there is nothing to stop: the
// result is 0 and *liveServer is its pid. Returns -1 with errno set, and no handles, when in doubt.
int launcherFindOrphans(const char* procPath, const char* prefix, uid_t uid, const char* mldrPath,
	int (*openHandle)(pid_t), int* handles, size_t max, pid_t* liveServer);

// Sends SIGKILL through the pidfds, so that a reused pid cannot be hit, then waits for the processes
// to exit and closes the handles. Returns 0, or -1 with errno set when one could not be stopped.
int launcherStopOrphans(const int* handles, size_t count);

// Finds and stops, max processes at a time, until none is left. Returns the number stopped, with
// *liveServer set as launcherFindOrphans() sets it, or -1 with errno set when some may still be
// running (EAGAIN: new ones kept appearing).
int launcherStopAllOrphans(const char* procPath, const char* prefix, uid_t uid, const char* mldrPath,
	int (*openHandle)(pid_t), int* handles, size_t max, pid_t* liveServer);

// Parses the first two NUL-terminated arguments from Linux /proc/PID/cmdline.
bool launcherServerCommandLineMatchesPrefix(const char* cmdline, size_t length,
	const char* prefix);

// The prefix argument of such a command line, or NULL when it has another shape.
const char* launcherServerCommandLinePrefix(const char* cmdline, size_t length,
	size_t* prefixLength);

// Whether the prefix argument of a darlingserver command line names the work directory that workdir describes.
bool launcherServerCommandLineMatchesWorkdir(const char* cmdline, size_t length,
	const struct stat* workdir);

// Extract the real uid from the Linux Uid status line. The real uid remains
// the invoking user even while darlingserver temporarily has effective uid 0.
bool launcherServerStatusRealUid(const char* status, size_t length, uid_t* uid);

// Whether the process whose /proc/PID/stat contents are given has exited: it is a zombie, left until
// its parent reaps it, or dead. False if the contents cannot be parsed.
bool launcherStatHasExited(const char* stat);

// Collects the pids of the processes below root in the process tree (children, their children and so
// on, not root itself) of procPath, as /proc is, into out, which holds up to max entries. Returns the
// number found, or -1 if the process list cannot be read. Used by the unprivileged non-root mode, where
// the container has no PID namespace of its own to end all its processes at once.
// procPath is normally /proc and is injectable for host-side tests.
int launcherCollectDescendants(const char* procPath, pid_t root, pid_t* out, size_t max);

// The process that darlingserver started first (launchd): the first entry of
// /proc/<parent>/task/<parent>/children. A kernel built without CONFIG_PROC_CHILDREN has no such file;
// when it cannot be opened, the oldest living child is found from the /proc/*/stat files instead.
// Returns 1 with *child set, 0 when there is none, -1 if the process list cannot be read.
// procPath is normally /proc and is injectable for host-side tests.
int launcherFindFirstChild(const char* procPath, pid_t parent, pid_t* child);

// Wait for the captured /proc/<pid> directory handles to exit under one
// monotonic timeout. Negative entries denote processes already gone.
bool launcherWaitForDescendants(const int* processFds, size_t count, unsigned timeoutMs);

#endif
