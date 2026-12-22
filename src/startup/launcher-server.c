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

#include <errno.h>
#include <stdbool.h>
#include <dirent.h>
#include <fcntl.h>
#include <limits.h>
#include <linux/nsfs.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>
#include "launcher-server.h"

static bool sameFile(const struct stat* a, const struct stat* b)
{
	return a->st_dev == b->st_dev && a->st_ino == b->st_ino;
}

static enum launcher_server_check lookupFailure(void)
{
	// A process that has exited (or a zombie) loses its exe link and its
	// namespace files.
	return (errno == ENOENT || errno == ESRCH) ? LAUNCHER_SERVER_GONE : LAUNCHER_SERVER_ERROR;
}

enum launcher_server_check launcherOpenServerMountNs(int procfd, const struct stat* exe,
	const struct stat* userNs, const struct stat* mntNs, int* nsfd)
{
	struct stat st;
	int fd, ownerfd;

	*nsfd = -1;

	if (fstatat(procfd, "exe", &st, 0) != 0)
		return lookupFailure();
	if (!sameFile(&st, exe))
		return LAUNCHER_SERVER_WRONG_EXE;

	fd = openat(procfd, "ns/mnt", O_RDONLY | O_CLOEXEC);
	if (fd < 0)
		return lookupFailure();

	ownerfd = ioctl(fd, NS_GET_USERNS);
	if (ownerfd < 0)
	{
		// EPERM: the owner is outside the caller's user namespace.
		enum launcher_server_check result = (errno == EPERM) ? LAUNCHER_SERVER_FOREIGN_USERNS : LAUNCHER_SERVER_ERROR;
		close(fd);
		return result;
	}
	if (fstat(ownerfd, &st) != 0)
	{
		close(ownerfd);
		close(fd);
		return LAUNCHER_SERVER_ERROR;
	}
	close(ownerfd);
	if (!sameFile(&st, userNs))
	{
		close(fd);
		return LAUNCHER_SERVER_FOREIGN_USERNS;
	}

	if (fstat(fd, &st) != 0)
	{
		close(fd);
		return LAUNCHER_SERVER_ERROR;
	}
	if (sameFile(&st, mntNs))
	{
		close(fd);
		return LAUNCHER_SERVER_SAME_MNTNS;
	}

	// The executable and the namespace were looked up through the same pinned
	// directory, so they belong to the same process. Make sure it was still
	// alive after the namespace was opened.
	if (fstatat(procfd, "exe", &st, 0) != 0)
	{
		enum launcher_server_check result = lookupFailure();
		close(fd);
		return result;
	}
	if (!sameFile(&st, exe))
	{
		close(fd);
		return LAUNCHER_SERVER_WRONG_EXE;
	}

	*nsfd = fd;
	return LAUNCHER_SERVER_OK;
}

int launcherServerRunsInMode(int procfd, enum launcher_mode mode,
	const struct stat* userNs, const struct stat* mntNs)
{
	struct stat serverUserNs, serverMntNs;
	bool sameUser, sameMnt;

	if (mode != LAUNCHER_MODE_ROOTLESS && mode != LAUNCHER_MODE_NONROOT)
		return 1;

	if (fstatat(procfd, "ns/user", &serverUserNs, 0) != 0 || fstatat(procfd, "ns/mnt", &serverMntNs, 0) != 0)
		return -1;
	sameUser = sameFile(&serverUserNs, userNs);
	sameMnt = sameFile(&serverMntNs, mntNs);

	if (mode == LAUNCHER_MODE_ROOTLESS)
		return sameUser ? 0 : 1;
	return (sameUser && sameMnt) ? 1 : 0;
}

enum launcher_server_check launcherOpenRootlessNamespaces(int procfd, const struct stat* exe, const struct stat* userNs,
	const struct stat* mntNs, int* userfd, int* mntfd)
{
	struct stat st;
	int user = -1, mnt = -1, owner = -1, parent = -1, result = LAUNCHER_SERVER_ERROR;
	uid_t ownerUid;

	*userfd = *mntfd = -1;

	if (fstatat(procfd, "exe", &st, 0) != 0)
		return lookupFailure();
	if (!sameFile(&st, exe))
		return LAUNCHER_SERVER_WRONG_EXE;

	user = openat(procfd, "ns/user", O_RDONLY | O_CLOEXEC);
	if (user < 0)
		return lookupFailure();
	mnt = openat(procfd, "ns/mnt", O_RDONLY | O_CLOEXEC);
	if (mnt < 0)
	{
		result = lookupFailure();
		goto fail;
	}

	// The container's user namespace must be a different one, a direct child of the launcher's, and
	// created by the invoking user (its owner is then the launcher's effective uid): the namespace
	// Rootless mode makes. Anything else is refused before it is joined.
	if (fstat(user, &st) != 0)
		goto fail;
	if (sameFile(&st, userNs))
	{
		result = LAUNCHER_SERVER_FOREIGN_USERNS;
		goto fail;
	}
	parent = ioctl(user, NS_GET_PARENT);
	if (parent < 0)
	{
		// EPERM: the parent is outside the launcher's user namespace.
		result = (errno == EPERM) ? LAUNCHER_SERVER_FOREIGN_USERNS : LAUNCHER_SERVER_ERROR;
		goto fail;
	}
	if (fstat(parent, &st) != 0)
		goto fail;
	if (!sameFile(&st, userNs))
	{
		result = LAUNCHER_SERVER_FOREIGN_USERNS;
		goto fail;
	}
	if (ioctl(user, NS_GET_OWNER_UID, &ownerUid) != 0)
		goto fail;
	if (ownerUid != geteuid())
	{
		result = LAUNCHER_SERVER_FOREIGN_USERNS;
		goto fail;
	}

	// The mount namespace must belong to that user namespace and be another one than the launcher's.
	owner = ioctl(mnt, NS_GET_USERNS);
	if (owner < 0)
	{
		result = (errno == EPERM) ? LAUNCHER_SERVER_FOREIGN_USERNS : LAUNCHER_SERVER_ERROR;
		goto fail;
	}
	{
		struct stat ownerSt, userSt;

		if (fstat(owner, &ownerSt) != 0 || fstat(user, &userSt) != 0)
			goto fail;
		if (!sameFile(&ownerSt, &userSt))
		{
			result = LAUNCHER_SERVER_FOREIGN_USERNS;
			goto fail;
		}
	}
	if (fstat(mnt, &st) != 0)
		goto fail;
	if (sameFile(&st, mntNs))
	{
		result = LAUNCHER_SERVER_SAME_MNTNS;
		goto fail;
	}

	// Both namespaces were opened through the same pinned directory: make sure the process was still
	// the server afterwards.
	if (fstatat(procfd, "exe", &st, 0) != 0)
	{
		result = lookupFailure();
		goto fail;
	}
	if (!sameFile(&st, exe))
	{
		result = LAUNCHER_SERVER_WRONG_EXE;
		goto fail;
	}

	close(owner);
	close(parent);
	*userfd = user;
	*mntfd = mnt;
	return LAUNCHER_SERVER_OK;

fail:
	if (owner >= 0)
		close(owner);
	if (parent >= 0)
		close(parent);
	if (mnt >= 0)
		close(mnt);
	if (user >= 0)
		close(user);
	return result;
}

// The prefix argument of a darlingserver command line (its second argument), or NULL.
static const char* serverPrefixArgument(const char* cmdline, size_t length, size_t* argumentLength)
{
	const char* firstEnd = memchr(cmdline, '\0', length);
	if (!firstEnd || firstEnd + 1 >= cmdline + length)
		return NULL;
	if ((size_t)(firstEnd - cmdline) != sizeof("darlingserver") - 1
		|| memcmp(cmdline, "darlingserver", sizeof("darlingserver") - 1) != 0)
		return NULL;
	const char* second = firstEnd + 1;
	const char* secondEnd = memchr(second, '\0', (size_t)(cmdline + length - second));
	if (!secondEnd)
		return NULL;
	*argumentLength = (size_t)(secondEnd - second);
	return second;
}

// Returns the prefix argument of a darlingserver command line, or NULL when the
// command line does not have the shape launcherServerCommandLineMatchesPrefix()
// describes. The result points into cmdline and is not NUL-terminated;
// *prefixLength receives its length.
const char* launcherServerCommandLinePrefix(const char* cmdline, size_t length,
	size_t* prefixLength)
{
	return serverPrefixArgument(cmdline, length, prefixLength);
}

bool launcherServerCommandLineMatchesPrefix(const char* cmdline, size_t length,
	const char* prefix)
{
	size_t argumentLength;
	const char* argument = serverPrefixArgument(cmdline, length, &argumentLength);
	size_t prefixLength = strlen(prefix);

	return argument != NULL && argumentLength == prefixLength && memcmp(argument, prefix, prefixLength) == 0;
}

bool launcherServerCommandLineMatchesWorkdir(const char* cmdline, size_t length,
	const struct stat* workdir)
{
	static const char suffix[] = ".workdir";
	char path[PATH_MAX + sizeof(suffix)];
	size_t argumentLength;
	const char* argument = serverPrefixArgument(cmdline, length, &argumentLength);
	struct stat st;

	if (argument == NULL || argumentLength == 0 || argumentLength >= PATH_MAX)
		return false;
	while (argumentLength > 1 && argument[argumentLength - 1] == '/')
		argumentLength--;
	memcpy(path, argument, argumentLength);
	memcpy(path + argumentLength, suffix, sizeof(suffix));
	return lstat(path, &st) == 0 && sameFile(&st, workdir);
}

static bool matchesPrefix(const char* cmdline, size_t length, const void* context)
{
	return launcherServerCommandLineMatchesPrefix(cmdline, length, (const char*) context);
}

static bool matchesWorkdir(const char* cmdline, size_t length, const void* context)
{
	return launcherServerCommandLineMatchesWorkdir(cmdline, length, (const struct stat*) context);
}

bool launcherServerStatusRealUid(const char* status, size_t length, uid_t* uid)
{
	const char* line = status;
	const char* limit = status + length;
	while (line < limit)
	{
		const char* end = memchr(line, '\n', (size_t)(limit - line));
		if (!end)
			end = limit;
		if ((size_t)(end - line) >= 4 && memcmp(line, "Uid:", 4) == 0)
		{
			const char* value = line + 4;
			while (value < end && (*value == ' ' || *value == '\t'))
				value++;
			if (value == end || *value < '0' || *value > '9')
				return false;
			errno = 0;
			char* parsedEnd;
			unsigned long parsed = strtoul(value, &parsedEnd, 10);
			if (errno != 0 || parsedEnd == value || parsedEnd > end || (uid_t)parsed != parsed)
				return false;
			*uid = (uid_t)parsed;
			return true;
		}
		line = end < limit ? end + 1 : limit;
	}
	return false;
}

static bool parsePid(const char* name, pid_t* pid)
{
	char* end;
	long value;
	errno = 0;
	value = strtol(name, &end, 10);
	if (errno != 0 || end == name || *end != '\0' || value <= 1 || value > INT_MAX)
		return false;
	*pid = (pid_t)value;
	return true;
}

// Scan only processes whose real uid is the invoking uid. A server can have
// effective uid 0 while it prepares its prefix, so proc-directory ownership
// is not a reliable identity check. Candidates are pinned through /proc/<pid>
// before status, executable and arguments are examined. The scan never signals
// or otherwise changes a process.
static int findServer(const char* procPath, bool (*matches)(const char*, size_t, const void*), const void* context,
	uid_t uid, const char* serverPath, pid_t* serverPid);

int launcherFindPrefixServer(const char* procPath, const char* prefix, uid_t uid,
	const char* serverPath, pid_t* serverPid)
{
	return findServer(procPath, matchesPrefix, prefix, uid, serverPath, serverPid);
}

int launcherFindWorkdirServer(const char* procPath, const struct stat* workdir, uid_t uid,
	const char* serverPath, pid_t* serverPid)
{
	return findServer(procPath, matchesWorkdir, workdir, uid, serverPath, serverPid);
}

static int findServer(const char* procPath, bool (*matches)(const char*, size_t, const void*), const void* context,
	uid_t uid, const char* serverPath, pid_t* serverPid)
{
	struct stat serverExe, userNs, mntNs;
	int procfd = -1, scanfd = -1;
	DIR* procDir = NULL;
	struct dirent* entry;
	int result = 0;

	*serverPid = 0;
	if (stat(serverPath, &serverExe) != 0 || stat("/proc/self/ns/user", &userNs) != 0
		|| stat("/proc/self/ns/mnt", &mntNs) != 0)
		return -1;

	procfd = open(procPath, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
	if (procfd < 0)
		return -1;
	scanfd = dup(procfd);
	if (scanfd < 0)
		goto error;
	procDir = fdopendir(scanfd);
	if (!procDir)
		goto error;
	scanfd = -1;

	for (;;)
	{
		errno = 0;
		entry = readdir(procDir);
		if (!entry)
		{
			if (errno != 0)
				goto error;
			break;
		}
		pid_t candidate;
		struct stat exe;
		int processfd, cmdfd, commfd, nsfd = -1;
		char cmdline[1024];
		char comm[64];
		char status[4096];
		ssize_t length;
		uid_t realUid;
		enum launcher_server_check check;

		if (!parsePid(entry->d_name, &candidate))
			continue;
		processfd = openat(procfd, entry->d_name, O_PATH | O_DIRECTORY | O_CLOEXEC);
		if (processfd < 0)
		{
			if (errno == ENOENT || errno == ESRCH || errno == EACCES)
				continue;
			goto error;
		}
		commfd = openat(processfd, "comm", O_RDONLY | O_CLOEXEC);
		if (commfd < 0)
		{
			int saved = errno;
			close(processfd);
			errno = saved;
			if (errno == ENOENT || errno == ESRCH || errno == EACCES)
				continue;
			goto error;
		}
		length = read(commfd, comm, sizeof(comm) - 1);
		int commError = errno;
		close(commfd);
		if (length < 0)
		{
			close(processfd);
			errno = commError;
			if (errno == ENOENT || errno == ESRCH || errno == EACCES)
				continue;
			goto error;
		}
		comm[length] = '\0';
		if (length > 0 && comm[length - 1] == '\n')
			comm[length - 1] = '\0';
		if (strcmp(comm, "darlingserver") != 0)
		{
			close(processfd);
			continue;
		}
		cmdfd = openat(processfd, "status", O_RDONLY | O_CLOEXEC);
		if (cmdfd < 0)
		{
			int saved = errno;
			close(processfd);
			errno = saved;
			if (errno == ENOENT || errno == ESRCH)
				continue;
			goto error;
		}
		length = read(cmdfd, status, sizeof(status));
		int statusError = errno;
		close(cmdfd);
		if (length < 0)
		{
			close(processfd);
			errno = statusError;
			goto error;
		}
		if ((size_t)length == sizeof(status))
			length--;
		status[length] = '\0';
		if (!launcherServerStatusRealUid(status, (size_t)length, &realUid))
		{
			close(processfd);
			goto error;
		}
		if (realUid != uid)
		{
			close(processfd);
			continue;
		}
		if (fstatat(processfd, "exe", &exe, 0) != 0)
		{
			int saved = errno;
			close(processfd);
			errno = saved;
			// EACCES/EPERM: a server of another user namespace (the userns mode's launcher runs as root of its own
			// namespace, where every server of the same real user matches the uid above, but only those of its own
			// namespace may be inspected). It is not one this launcher could join, and refusing here kept a userns
			// container from starting while any other Darling container (another container) ran.
			if (errno == ENOENT || errno == ESRCH || errno == EACCES || errno == EPERM)
				continue;
			goto error;
		}
		if (!sameFile(&exe, &serverExe))
		{
			close(processfd);
			continue;
		}
		cmdfd = openat(processfd, "cmdline", O_RDONLY | O_CLOEXEC);
		if (cmdfd < 0)
		{
			int saved = errno;
			close(processfd);
			errno = saved;
			if (errno == ENOENT || errno == ESRCH)
				continue;
			goto error;
		}
		length = read(cmdfd, cmdline, sizeof(cmdline));
		int readError = errno;
		close(cmdfd);
		if (length < 0)
		{
			close(processfd);
			errno = readError;
			goto error;
		}
		if (!matches(cmdline, (size_t)length, context))
		{
			close(processfd);
			continue;
		}

		// Recheck the pinned process after reading cmdline. A vanished process
		// is not a live server; a changed executable cannot be trusted.
		check = launcherOpenServerMountNs(processfd, &serverExe, &userNs, &mntNs, &nsfd);
		if (nsfd >= 0)
			close(nsfd);
		close(processfd);
		if (check == LAUNCHER_SERVER_GONE || check == LAUNCHER_SERVER_WRONG_EXE)
			continue;
		if (check == LAUNCHER_SERVER_ERROR)
			goto error;
		*serverPid = candidate;
		result = 1;
		break;
	}
	closedir(procDir);
	close(procfd);
	return result;

error:
	if (procDir)
		closedir(procDir);
	if (scanfd >= 0)
		close(scanfd);
	if (procfd >= 0)
		close(procfd);
	return -1;
}

bool launcherStatusIsNamespaceInit(const char* status, size_t length)
{
	const char* line = status;
	const char* limit = status + length;

	while (line < limit)
	{
		const char* end = memchr(line, '\n', (size_t)(limit - line));
		if (!end)
			end = limit;
		if ((size_t)(end - line) >= 6 && memcmp(line, "NSpid:", 6) == 0)
		{
			unsigned long last = 0;
			size_t entries = 0;
			const char* value = line + 6;

			while (value < end)
			{
				char* parsedEnd;

				while (value < end && (*value == ' ' || *value == '\t'))
					value++;
				if (value == end)
					break;
				if (*value < '0' || *value > '9')
					return false;
				errno = 0;
				last = strtoul(value, &parsedEnd, 10);
				if (errno != 0 || parsedEnd == value || parsedEnd > end)
					return false;
				entries++;
				value = parsedEnd;
			}
			return entries > 1 && last == 1;
		}
		line = end < limit ? end + 1 : limit;
	}
	return false;
}

bool launcherEnvironmentHas(const char* environ, size_t length, const char* name, const char* value)
{
	size_t nameLength = strlen(name), valueLength = strlen(value);
	const char* entry = environ;
	const char* limit = environ + length;

	while (entry < limit)
	{
		const char* end = memchr(entry, '\0', (size_t)(limit - entry));
		size_t entryLength = (size_t)((end ? end : limit) - entry);

		if (entryLength == nameLength + 1 + valueLength && memcmp(entry, name, nameLength) == 0
			&& entry[nameLength] == '=' && memcmp(entry + nameLength + 1, value, valueLength) == 0)
			return true;
		if (!end)
			break;
		entry = end + 1;
	}
	return false;
}

// Reads a whole small file of a pinned /proc/<pid> directory into a buffer
// that the caller frees. Returns false with errno set on failure.
static bool readProcFile(int processfd, const char* name, size_t maxLength, char** data, size_t* length)
{
	int fd = openat(processfd, name, O_RDONLY | O_CLOEXEC);
	char* buffer;
	size_t used = 0;

	if (fd < 0)
		return false;
	buffer = malloc(maxLength + 1);
	if (!buffer)
	{
		close(fd);
		errno = ENOMEM;
		return false;
	}
	for (;;)
	{
		ssize_t got = read(fd, buffer + used, maxLength - used);

		if (got < 0)
		{
			int saved = errno;
			free(buffer);
			close(fd);
			errno = saved;
			return false;
		}
		if (got == 0)
			break;
		used += (size_t)got;
		if (used == maxLength)
			break;
	}
	close(fd);
	buffer[used] = '\0';
	*data = buffer;
	*length = used;
	return true;
}

int launcherFindOrphanedInit(const char* procPath, const char* prefix, uid_t uid,
	const char* mldrPath, pid_t* pid)
{
	struct stat mldrExe;
	int procfd, scanfd, result = 0;
	DIR* procDir;
	struct dirent* entry;
	char socketPath[PATH_MAX + 32];

	*pid = 0;
	if (snprintf(socketPath, sizeof(socketPath), "%s/.darlingserver.sock", prefix) >= (int)sizeof(socketPath)
		|| stat(mldrPath, &mldrExe) != 0)
		return -1;

	procfd = open(procPath, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
	if (procfd < 0)
		return -1;
	scanfd = dup(procfd);
	procDir = scanfd >= 0 ? fdopendir(scanfd) : NULL;
	if (!procDir)
	{
		if (scanfd >= 0)
			close(scanfd);
		close(procfd);
		return -1;
	}

	for (;;)
	{
		pid_t candidate;
		struct stat exe;
		int processfd;
		char* data;
		size_t length;
		uid_t realUid;
		bool matches;

		errno = 0;
		entry = readdir(procDir);
		if (!entry)
		{
			if (errno != 0)
				result = -1;
			break;
		}
		if (!parsePid(entry->d_name, &candidate))
			continue;
		processfd = openat(procfd, entry->d_name, O_PATH | O_DIRECTORY | O_CLOEXEC);
		if (processfd < 0)
		{
			if (errno == ENOENT || errno == ESRCH || errno == EACCES)
				continue;
			result = -1;
			break;
		}

		// A process that disappears or cannot be read is not our candidate;
		// the cheap, discriminating checks come first.
		if (fstatat(processfd, "exe", &exe, 0) != 0 || !sameFile(&exe, &mldrExe)
			|| !readProcFile(processfd, "status", 8192, &data, &length))
		{
			close(processfd);
			continue;
		}
		matches = launcherServerStatusRealUid(data, length, &realUid) && realUid == uid
			&& launcherStatusIsNamespaceInit(data, length);
		free(data);
		if (!matches || !readProcFile(processfd, "environ", 1024 * 1024, &data, &length))
		{
			close(processfd);
			continue;
		}
		matches = launcherEnvironmentHas(data, length, "__mldr_sockpath", socketPath);
		free(data);
		// The pinned directory still names the same live process.
		matches = matches && fstatat(processfd, "exe", &exe, 0) == 0 && sameFile(&exe, &mldrExe);
		close(processfd);
		if (matches)
		{
			*pid = candidate;
			result = 1;
			break;
		}
	}
	closedir(procDir);
	close(procfd);
	return result;
}

// The state and the parent of the process whose /proc/PID/stat contents are given. The name field is
// in parentheses and may hold spaces and parentheses, so the fields after it start after the last one.
static bool parseStat(const char* stat, char* state, pid_t* parent)
{
	const char* end = strrchr(stat, ')');
	int ppid;

	if (end == NULL || sscanf(end + 1, " %c %d", state, &ppid) != 2 || ppid < 0)
		return false;
	*parent = (pid_t) ppid;
	return true;
}

// The time the process started, the 22nd field of /proc/PID/stat (the state is the 3rd).
static bool parseStartTime(const char* stat, unsigned long long* startTime)
{
	const char* field = strrchr(stat, ')');

	for (int i = 2; field != NULL && i < 22; i++)
		field = strchr(field + 1, ' ');
	return field != NULL && sscanf(field, " %llu", startTime) == 1;
}

int launcherFindFirstChild(const char* procPath, pid_t parent, pid_t* child)
{
	char path[PATH_MAX];
	unsigned long long oldest = 0;
	struct dirent* ent;
	FILE* file;
	DIR* dir;
	int found = 0;

	*child = 0;
	if (snprintf(path, sizeof(path), "%s/%d/task/%d/children", procPath, (int) parent, (int) parent) >= (int) sizeof(path))
		return -1;
	file = fopen(path, "r");
	if (file != NULL)
	{
		int pid;

		found = fscanf(file, "%d", &pid) == 1;
		if (found)
			*child = (pid_t) pid;
		fclose(file);
		return found;
	}

	dir = opendir(procPath);
	if (dir == NULL)
		return -1;
	while ((ent = readdir(dir)) != NULL)
	{
		char* endptr;
		long pid = strtol(ent->d_name, &endptr, 10);
		char name[64], buffer[1024];
		unsigned long long startTime;
		pid_t ppid;
		char state;
		ssize_t got;
		int fd;

		if (*endptr != '\0' || endptr == ent->d_name || pid <= 0)
			continue;
		snprintf(name, sizeof(name), "%ld/stat", pid);
		fd = openat(dirfd(dir), name, O_RDONLY | O_CLOEXEC);
		if (fd < 0)
			continue;
		got = read(fd, buffer, sizeof(buffer) - 1);
		close(fd);
		if (got <= 0)
			continue;
		buffer[got] = '\0';
		if (!parseStat(buffer, &state, &ppid) || ppid != parent || state == 'Z' || state == 'X'
			|| !parseStartTime(buffer, &startTime))
			continue;
		if (!found || startTime < oldest || (startTime == oldest && pid < *child))
		{
			oldest = startTime;
			*child = (pid_t) pid;
			found = 1;
		}
	}
	closedir(dir);
	return found;
}

bool launcherStatHasExited(const char* stat)
{
	char state;
	pid_t parent;

	return parseStat(stat, &state, &parent) && (state == 'Z' || state == 'X');
}

bool launcherWaitForDescendants(const int* processFds, size_t count, unsigned timeoutMs)
{
	struct timespec start, now;

	if (clock_gettime(CLOCK_MONOTONIC, &start) != 0)
		return false;
	for (size_t i = 0; i < count; i++)
	{
		if (processFds[i] < 0)
			continue;
		for (;;)
		{
			char* record;
			size_t length;
			char state;
			pid_t parent;

			if (!readProcFile(processFds[i], "stat", 4096, &record, &length))
			{
				if (errno == ENOENT || errno == ESRCH)
					break;
				return false;
			}
			bool valid = parseStat(record, &state, &parent);
			free(record);
			if (!valid)
			{
				errno = EIO;
				return false;
			}
			if (state == 'Z' || state == 'X')
				break;
			if (clock_gettime(CLOCK_MONOTONIC, &now) != 0)
				return false;
			long long elapsed = (now.tv_sec - start.tv_sec) * 1000LL +
				(now.tv_nsec - start.tv_nsec) / 1000000;
			if (elapsed >= timeoutMs)
			{
				errno = ETIMEDOUT;
				return false;
			}
			unsigned remaining = timeoutMs - elapsed;
			usleep((remaining < 10 ? remaining : 10) * 1000);
		}
	}
	return true;
}

int launcherCollectDescendants(const char* procPath, pid_t root, pid_t* out, size_t max)
{
	enum { MAX_PROCESSES = 1 << 18 };
	DIR* dir = opendir(procPath);
	struct dirent* ent;
	pid_t* pids = NULL;
	pid_t* parents = NULL;
	size_t count = 0, capacity = 0;
	int dirFd;

	if (dir == NULL)
		return -1;
	dirFd = dirfd(dir);

	while ((ent = readdir(dir)) != NULL)
	{
		char* endptr;
		long pid = strtol(ent->d_name, &endptr, 10);
		char path[64], buffer[1024];
		pid_t parent;
		char state;
		int fd;
		ssize_t got;

		if (*endptr != '\0' || endptr == ent->d_name || pid <= 0)
			continue;
		snprintf(path, sizeof(path), "%ld/stat", pid);
		fd = openat(dirFd, path, O_RDONLY | O_CLOEXEC);
		if (fd < 0)
			continue;
		got = read(fd, buffer, sizeof(buffer) - 1);
		close(fd);
		if (got <= 0)
			continue;
		buffer[got] = '\0';
		if (!parseStat(buffer, &state, &parent))
			continue;

		if (count == capacity)
		{
			size_t newCapacity = capacity ? capacity * 2 : 256;
			pid_t* newPids = realloc(pids, newCapacity * sizeof(pid_t));
			pid_t* newParents;

			if (newPids == NULL)
				goto fail;
			pids = newPids;
			newParents = realloc(parents, newCapacity * sizeof(pid_t));
			if (newParents == NULL)
				goto fail;
			parents = newParents;
			capacity = newCapacity;
		}
		if (count == MAX_PROCESSES)
			goto fail;
		pids[count] = (pid_t) pid;
		parents[count] = parent;
		count++;
	}
	closedir(dir);
	dir = NULL;

	// Breadth first, through a queue that starts with root itself.
	pid_t* queue = malloc((max + 1) * sizeof(pid_t));
	size_t tail = 1;

	if (queue == NULL)
		goto fail;
	queue[0] = root;
	for (size_t head = 0; head < tail; head++)
	{
		for (size_t i = 0; i < count && tail <= max; i++)
		{
			bool known = false;

			if (parents[i] != queue[head])
				continue;
			for (size_t seen = 0; seen < tail && !known; seen++)
				known = queue[seen] == pids[i];
			if (!known)
				queue[tail++] = pids[i];
		}
	}
	if (tail > 1)
		memcpy(out, queue + 1, (tail - 1) * sizeof(pid_t));
	free(queue);
	free(pids);
	free(parents);
	return (int) (tail - 1);

fail:
	if (dir != NULL)
		closedir(dir);
	free(pids);
	free(parents);
	return -1;
}
