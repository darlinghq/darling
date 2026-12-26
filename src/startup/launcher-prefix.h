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

#ifndef _LAUNCHER_PREFIX_H
#define _LAUNCHER_PREFIX_H

#include <stdbool.h>
#include <stddef.h>
#include <sys/types.h>

struct sockaddr_un;

enum launcher_prefix_check
{
	LAUNCHER_PREFIX_OK = 0,
	LAUNCHER_PREFIX_EMPTY,
	LAUNCHER_PREFIX_RELATIVE,
	LAUNCHER_PREFIX_TOO_LONG,
};

// The longest prefix path the launcher accepts. The paths it builds from the
// prefix (the prefix plus a name inside it) must fit into PATH_MAX-sized buffers.
size_t launcherMaxPrefixLength(void);

// Checks a prefix path before anything is done with it. It must be absolute,
// so that it means the same to the launcher, darlingserver and the container.
enum launcher_prefix_check launcherCheckPrefix(const char* prefix);

// A message for the user, or NULL for LAUNCHER_PREFIX_OK.
const char* launcherPrefixCheckMessage(enum launcher_prefix_check check);

// Whether a group is the user's private group: the user's primary group, named
// like the user and with no other listed members. This is the scheme under
// which a umask of 002 is the default.
bool launcherGroupIsUserPrivate(gid_t groupGid, const char* groupName, char* const* groupMembers,
	gid_t userGid, const char* userName);

// Whether an existing prefix directory with this mode may be used. The prefix
// root holds the darlingserver socket, and the container's files below it, so
// no other user may be able to write it: not others, and not its group unless
// that group is the user's private group (groupIsUserPrivate).
bool launcherPrefixModeAcceptable(mode_t mode, bool groupIsUserPrivate);

// Writes prefix followed by suffix into out (size bytes, normally sun_path).
// Returns false, leaving an empty string, if it does not fit.
bool launcherSocketPath(char* out, size_t size, const char* prefix, const char* suffix);

// Like launcherSocketPath(), but names the socket through an open descriptor of
// the directory that suffix is relative to: "/proc/self/fd/<dirfd><suffix>".
// The result is short whatever the directory's own path is, so a socket in a
// prefix of any length can be reached through sun_path.
bool launcherDirSocketPath(char* out, size_t size, int dirfd, const char* suffix);

// Connects a new stream socket to the Unix socket at addr. A server binds its
// socket file before it listens, and a connection in between is refused, so a
// refusal is retried until waitMs milliseconds have passed. Returns the
// connected descriptor, or -1 with errno set.
int launcherConnectUnixSocket(const struct sockaddr_un* addr, unsigned int waitMs);

// Whether something answers on the socket `suffix` in `prefix` (normally
// shellspawn's, SHELLSPAWN_SOCKPATH). The socket file is in the prefix, so it
// reaches whatever is listening there from any process that reaches the prefix,
// including one that cannot see the container's processes: every `flatpak run`
// of an application gets a PID namespace of its own, and the darlingserver the
// run before started is not in /proc of the next one while its socket is still
// in the prefix. A socket file a server left behind when it exited refuses the
// connection, so a connection is what tells a live container from a stale file;
// it is made and closed, which a server sees as a client that came and went.
// waitMs bounds the attempts, as in launcherConnectUnixSocket(): 0 asks once,
// which is what an existing container answers.
bool launcherPrefixSocketAnswers(const char* prefix, const char* suffix, unsigned int waitMs);

enum launcher_socket_wait
{
	LAUNCHER_SOCKET_READY,
	// The server exited (and was reaped) first: the socket will never come.
	LAUNCHER_SOCKET_SERVER_EXITED,
	LAUNCHER_SOCKET_TIMED_OUT,
	// waitpid() failed (server is not a child of the caller); errno is set.
	LAUNCHER_SOCKET_WAIT_FAILED,
};

// Waits up to waitMs milliseconds for a file at path, as faccessat() with
// AT_EACCESS sees it, while server, a child of the caller, is running. On
// LAUNCHER_SOCKET_SERVER_EXITED *status holds the server's wait status.
enum launcher_socket_wait launcherWaitForServerSocket(const char* path, pid_t server, unsigned int waitMs, int* status);

#endif
