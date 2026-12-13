// Copyright (C) 2026 Lubos Dolezel

#include <errno.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

static int child_state(pid_t expected_session)
{
	pid_t pid = getpid();
	pid_t group = getpgid(0);
	pid_t session = getsid(0);
	if (expected_session == 0)
		expected_session = pid;

	fprintf(stderr, "child pid=%ld group=%ld session=%ld expected_session=%ld\n",
		(long)pid, (long)group, (long)session, (long)expected_session);
	if (group != pid || session != expected_session)
		return 1;

	// Both spawn modes make this child a process-group leader.
	errno = 0;
	if (setsid() != -1 || errno != EPERM) {
		fprintf(stderr, "setsid as group leader: expected EPERM, got errno=%d\n", errno);
		return 1;
	}
	return 0;
}

static int check_spawn(const char *path, short flags, pid_t expected_session)
{
	char session[32];
	snprintf(session, sizeof(session), "%ld", (long)expected_session);
	char *const argv[] = {(char *)path, session, NULL};

	posix_spawnattr_t attr;
	int error = posix_spawnattr_init(&attr);
	if (error != 0) {
		fprintf(stderr, "posix_spawnattr_init: %s\n", strerror(error));
		return 1;
	}
	error = posix_spawnattr_setflags(&attr, flags);
	if (!error && flags == POSIX_SPAWN_SETPGROUP)
		error = posix_spawnattr_setpgroup(&attr, 0);

	pid_t child;
	if (!error)
		error = posix_spawn(&child, path, NULL, &attr, argv, environ);
	posix_spawnattr_destroy(&attr);
	if (error != 0) {
		fprintf(stderr, "spawn with flags %#x: %s\n", (unsigned)flags, strerror(error));
		return 1;
	}

	int status;
	if (waitpid(child, &status, 0) != child) {
		perror("waitpid");
		return 1;
	}
	return !WIFEXITED(status) || WEXITSTATUS(status) != 0;
}

int main(int argc, char **argv)
{
	if (argc == 2)
		return child_state((pid_t)strtol(argv[1], NULL, 10));
	if (argc != 1)
		return 2;

	pid_t group = getpgid(0);
	pid_t session = getsid(0);
	int query_failed = group <= 0 || session <= 0;
	int new_group_failed = check_spawn(argv[0], POSIX_SPAWN_SETPGROUP, session);
	int new_session_failed = check_spawn(argv[0], POSIX_SPAWN_SETSID, 0);
	if (query_failed || new_group_failed || new_session_failed)
		return 1;
	return getpgid(0) != group || getsid(0) != session;
}
