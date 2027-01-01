// CFLAGS: -Wall -Wextra -Werror
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* Verifies CoreOCModules.framework loads, exports the five Xcode 26 names, and prints the name + aborts if called. */

#include <dlfcn.h>
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

static int check_fail_loud(void *image, const char *name)
{
	void (*fn)(void) = (void (*)(void))dlsym(image, name);
	if (!fn) {
		fprintf(stderr, "FAIL: missing %s\n", name);
		return 1;
	}
	int fds[2];
	if (pipe(fds) != 0) {
		fprintf(stderr, "FAIL: pipe\n");
		return 1;
	}
	fflush(stdout);
	fflush(stderr);
	pid_t child = fork();
	if (child < 0) {
		if (fds[0] != STDERR_FILENO)
			close(fds[0]);
		close(fds[1]);
		fprintf(stderr, "FAIL: fork\n");
		return 1;
	}
	if (child == 0) {
		if (dup2(fds[1], STDERR_FILENO) < 0)
			_exit(127);
		if (fds[0] != STDERR_FILENO)
			close(fds[0]);
		if (fds[1] != STDERR_FILENO)
			close(fds[1]);
		struct rlimit zero = { 0, 0 };
		setrlimit(RLIMIT_CORE, &zero);
		fn();
		_exit(0);
	}
	close(fds[1]);
	char msg[512] = { 0 };
	size_t len = 0;
	for (;;) {
		char buf[128];
		ssize_t n = read(fds[0], buf, sizeof(buf));
		if (n < 0) {
			if (errno == EINTR)
				continue;
			break;
		}
		if (n == 0)
			break;
		for (ssize_t i = 0; i < n && len < sizeof(msg) - 1; i++)
			msg[len++] = buf[i];
	}
	close(fds[0]);
	int status = 0;
	pid_t w;
	do {
		w = waitpid(child, &status, 0);
	} while (w < 0 && errno == EINTR);
	if (w < 0 || !WIFSIGNALED(status) || WTERMSIG(status) != SIGABRT) {
		fprintf(stderr, "FAIL: %s did not abort\n", name);
		return 1;
	}
	if (strstr(msg, name) == NULL) {
		fprintf(stderr, "FAIL: %s stderr missing name: %s\n", name, msg);
		return 1;
	}
	return 0;
}

int main(void)
{
	int failures = 0;
	void *image = dlopen("/System/Library/PrivateFrameworks/CoreOCModules.framework/CoreOCModules", RTLD_NOW | RTLD_FIRST);
	if (!image) {
		fprintf(stderr, "FAIL: dlopen: %s\n", dlerror());
		return 1;
	}
	static const char *const names[] = {
		"OCNonModularSPI_CMPhoto_HeicReadCreate",
		"OCNonModularSPI_CMPhoto_HeicReadDestroy",
		"OCNonModularSPI_CMPhoto_HeicReadStart",
		"OCNonModularSPI_CMPhoto_HeicReadStop",
		"OCNonModularSPI_CMPhoto_readVersion",
	};
	for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++)
		failures += check_fail_loud(image, names[i]);
	printf("%s\n", failures ? "FAIL" : "PASS");
	return failures != 0;
}
