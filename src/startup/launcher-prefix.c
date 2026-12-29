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
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include "launcher-prefix.h"

// The launcher's limit since before the socket paths were bounded.
#define LAUNCHER_PREFIX_MAX_LENGTH 255

size_t launcherMaxPrefixLength(void)
{
	return LAUNCHER_PREFIX_MAX_LENGTH;
}

enum launcher_prefix_check launcherCheckPrefix(const char* prefix)
{
	if (prefix[0] == '\0')
		return LAUNCHER_PREFIX_EMPTY;
	if (prefix[0] != '/')
		return LAUNCHER_PREFIX_RELATIVE;
	if (strlen(prefix) > launcherMaxPrefixLength())
		return LAUNCHER_PREFIX_TOO_LONG;
	return LAUNCHER_PREFIX_OK;
}

const char* launcherPrefixCheckMessage(enum launcher_prefix_check check)
{
	switch (check)
	{
		case LAUNCHER_PREFIX_OK:
			return NULL;
		case LAUNCHER_PREFIX_EMPTY:
			return "The prefix path is empty";
		case LAUNCHER_PREFIX_RELATIVE:
			return "The prefix path must be absolute";
		case LAUNCHER_PREFIX_TOO_LONG:
			return "The prefix path is too long";
	}
	return "The prefix path is not valid";
}

bool launcherGroupIsUserPrivate(gid_t groupGid, const char* groupName, char* const* groupMembers,
	gid_t userGid, const char* userName)
{
	if (groupGid != userGid || strcmp(groupName, userName) != 0)
		return false;

	for (size_t i = 0; groupMembers != NULL && groupMembers[i] != NULL; i++)
	{
		if (strcmp(groupMembers[i], userName) != 0)
			return false;
	}
	return true;
}

bool launcherPrefixModeAcceptable(mode_t mode, bool groupIsUserPrivate)
{
	if (mode & S_IWOTH)
		return false;
	if ((mode & S_IWGRP) && !groupIsUserPrivate)
		return false;
	return true;
}

bool launcherSocketPath(char* out, size_t size, const char* prefix, const char* suffix)
{
	int len;

	if (size == 0)
		return false;

	len = snprintf(out, size, "%s%s", prefix, suffix);
	if (len < 0 || (size_t) len >= size)
	{
		out[0] = '\0';
		return false;
	}
	return true;
}

bool launcherDirSocketPath(char* out, size_t size, int dirfd, const char* suffix)
{
	char dir[32];

	if (dirfd < 0)
	{
		if (size > 0)
			out[0] = '\0';
		return false;
	}

	snprintf(dir, sizeof(dir), "/proc/self/fd/%d", dirfd);
	return launcherSocketPath(out, size, dir, suffix);
}

int launcherConnectUnixSocket(const struct sockaddr_un* addr, unsigned int waitMs)
{
	const struct timespec pause = { .tv_sec = 0, .tv_nsec = 20 * 1000 * 1000 };
	unsigned int waited = 0;

	for (;;)
	{
		int sockfd = socket(AF_UNIX, SOCK_STREAM, 0);
		if (sockfd == -1)
			return -1;

		if (connect(sockfd, (const struct sockaddr*) addr, sizeof(*addr)) == 0)
			return sockfd;

		int err = errno;
		close(sockfd);
		if (err != ECONNREFUSED || waited >= waitMs)
		{
			errno = err;
			return -1;
		}

		nanosleep(&pause, NULL);
		waited += 20;
	}
}

bool launcherPrefixSocketAnswers(const char* prefix, const char* suffix, unsigned int waitMs)
{
	struct sockaddr_un addr;
	int prefixfd, sockfd;

	prefixfd = open(prefix, O_PATH | O_DIRECTORY | O_CLOEXEC);
	if (prefixfd < 0)
		return false;

	memset(&addr, 0, sizeof(addr));
	addr.sun_family = AF_UNIX;
	if (!launcherDirSocketPath(addr.sun_path, sizeof(addr.sun_path), prefixfd, suffix))
	{
		close(prefixfd);
		return false;
	}

	// The path names the socket through this descriptor, so it stays open until the connection is
	// made (as in connectToShellspawn()).
	sockfd = launcherConnectUnixSocket(&addr, waitMs);
	close(prefixfd);
	if (sockfd < 0)
		return false;

	close(sockfd);
	return true;
}

enum launcher_socket_wait launcherWaitForServerSocket(const char* path, pid_t server, unsigned int waitMs, int* status)
{
	const struct timespec pause = { .tv_sec = 0, .tv_nsec = 10 * 1000 * 1000 };
	unsigned int waited = 0;

	for (;;)
	{
		if (faccessat(AT_FDCWD, path, F_OK, AT_EACCESS) == 0)
			return LAUNCHER_SOCKET_READY;
		pid_t reaped;
		do
			reaped = waitpid(server, status, WNOHANG);
		while (reaped < 0 && errno == EINTR);
		if (reaped == server)
			return LAUNCHER_SOCKET_SERVER_EXITED;
		if (reaped < 0)
			return LAUNCHER_SOCKET_WAIT_FAILED;
		if (waited >= waitMs)
			return LAUNCHER_SOCKET_TIMED_OUT;

		nanosleep(&pause, NULL);
		waited += 10;
	}
}
