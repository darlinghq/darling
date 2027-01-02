/*
 * This file is part of Darling.
 *
 * Copyright (C) 2027 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

// Runs itself under xtrace and looks for its own system calls, their arguments and results in the trace.
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static int failures;

static void check(int ok, const char* what)
{
	printf("%s %s\n", ok ? "ok  " : "FAIL", what);
	failures += !ok;
}

static void* close_bad_descriptor(void* ready)
{
	close(1234);
	write(*(int*)ready, "", 1);
	// the program ends first
	while (1)
		pause();
	return NULL;
}

static int traced(void)
{
	pthread_t thread;
	int ready[2];
	char byte;
	int fd = open("/etc/passwd", O_RDONLY);

	if (fd < 0 || lseek(fd, 5, SEEK_SET) != 5)
		return 1;
	close(fd);
	if (access("/nonexistent-xtrace", F_OK) != -1 || errno != ENOENT)
		return 2;
	if (pipe(ready) != 0 || pthread_create(&thread, NULL, close_bad_descriptor, &ready[1]) != 0 || read(ready[0], &byte, 1) != 1)
		return 3;
	return 7;
}

int main(int argc, char** argv)
{
	static char trace[1 << 20];
	size_t length = 0;
	ssize_t got;
	int ends[2], status = 0;
	pid_t pid;

	if (argc > 1)
		return traced();

	if (pipe(ends) != 0)
		return 1;
	pid = fork();
	if (pid == 0)
	{
		dup2(ends[1], STDOUT_FILENO);
		dup2(ends[1], STDERR_FILENO);
		close(ends[0]);
		close(ends[1]);
		setenv("XTRACE_NO_COLOR", "1", 1);
		execl("/usr/bin/xtrace", "xtrace", argv[0], "traced", (char*)NULL);
		_exit(127);
	}
	close(ends[1]);
	while (length < sizeof(trace) - 1 && (got = read(ends[0], trace + length, sizeof(trace) - 1 - length)) > 0)
		length += got;
	close(ends[0]);
	waitpid(pid, &status, 0);

	check(WIFEXITED(status) && WEXITSTATUS(status) == 7, "the program works as without xtrace");
	check(strstr(trace, "open(\"/etc/passwd\"") != NULL, "open() with its path");
	check(strstr(trace, "lseek(") != NULL, "lseek()");
	check(strstr(trace, "access(\"/nonexistent-xtrace\"") != NULL, "access() with its path");
	check(strstr(trace, "[0] ") == NULL, "every call has the number of its thread");
	check(strstr(trace, "close(1234)") != NULL, "a call of another thread");
	if (failures != 0)
		fwrite(trace, 1, length, stdout);
	return failures != 0;
}
