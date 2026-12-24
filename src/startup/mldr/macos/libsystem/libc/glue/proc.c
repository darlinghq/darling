// SPDX-License-Identifier: GPL-3.0-only
// Minimal popen, pclose, and system over raw Darwin arm64 BSD fork, dup2, execve, and wait4.
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "syscall.h"

extern char **environ;
extern void libsystem_lock(volatile unsigned *);
extern void libsystem_unlock(volatile unsigned *);

struct popen_node {
	struct popen_node *next;
	FILE *fp;
	pid_t pid;
	int fd;
};

static struct popen_node *popen_head;
static volatile unsigned popen_lock;

static long raw_fork(void)
{
	register long x0 __asm__("x0") = 0;
	register long x1 __asm__("x1") = 0;
	register long x16 __asm__("x16") = SYS_fork;
	__asm__ __volatile__(
		"svc #0x80\n\t"
		"b.cc 1f\n\t"
		"neg x0, x0\n\t"
		"b 2f\n"
		"1:\n\t"
		"cbz x1, 2f\n\t"
		"mov x0, #0\n"
		"2:"
		: "+r"(x0), "+r"(x1)
		: "r"(x16)
		: "memory", "cc");
	return x0;
}

static int wait_child(pid_t pid, int *status)
{
	long r;
	do {
		r = __syscall4(SYS_wait4, (long)pid, (long)status, 0, 0);
	} while (r == -EINTR);
	if (r < 0) {
		errno = (int)-r;
		return -1;
	}
	return 0;
}

int system(const char *cmd)
{
	if (!cmd) {
		int saved = errno;
		int ok = access("/bin/sh", 1) == 0 ? 1 : 0;
		errno = saved;
		return ok;
	}
	long pid = raw_fork();
	if (pid < 0) {
		errno = (int)-pid;
		return -1;
	}
	if (pid == 0) {
		char *argv[4];
		argv[0] = "sh";
		argv[1] = "-c";
		argv[2] = (char *)cmd;
		argv[3] = 0;
		__syscall3(SYS_execve, (long)"/bin/sh", (long)argv, (long)environ);
		_exit(127);
	}
	int st = 0;
	if (wait_child((pid_t)pid, &st) < 0) return -1;
	return st;
}

FILE *popen(const char *cmd, const char *mode)
{
	if (!cmd || !mode ||
	    (mode[0] != 'r' && mode[0] != 'w') ||
	    (mode[1] != '\0' && (mode[1] != 'e' || mode[2] != '\0'))) {
		errno = EINVAL;
		return 0;
	}
	int is_write = (mode[0] == 'w');
	int cloexec = (mode[1] == 'e');
	int pfd[2];
	if (pipe(pfd) < 0) return 0;
	int parent_fd = is_write ? pfd[1] : pfd[0];
	int child_fd = is_write ? pfd[0] : pfd[1];
	int target_fd = is_write ? 0 : 1;
	if (cloexec && fcntl(parent_fd, F_SETFD, FD_CLOEXEC) < 0) {
		int e = errno;
		__syscall1(SYS_close, parent_fd);
		__syscall1(SYS_close, child_fd);
		errno = e;
		return 0;
	}
	struct popen_node *node = malloc(sizeof *node);
	if (!node) {
		int e = errno;
		__syscall1(SYS_close, parent_fd);
		__syscall1(SYS_close, child_fd);
		errno = e;
		return 0;
	}
	FILE *fp = fdopen(parent_fd, is_write ? "w" : "r");
	if (!fp) {
		int e = errno;
		free(node);
		__syscall1(SYS_close, parent_fd);
		__syscall1(SYS_close, child_fd);
		errno = e;
		return 0;
	}
	libsystem_lock(&popen_lock);
	long pid = raw_fork();
	if (pid == 0) {
		for (struct popen_node *n = popen_head; n; n = n->next) {
			if (n->fd != child_fd && n->fd != target_fd)
				__syscall1(SYS_close, n->fd);
		}
		if (child_fd != target_fd) {
			if (__syscall2(SYS_dup2, child_fd, target_fd) < 0) _exit(127);
			__syscall1(SYS_close, child_fd);
		}
		if (parent_fd != target_fd)
			__syscall1(SYS_close, parent_fd);
		char *argv[4];
		argv[0] = "sh";
		argv[1] = "-c";
		argv[2] = (char *)cmd;
		argv[3] = 0;
		__syscall3(SYS_execve, (long)"/bin/sh", (long)argv, (long)environ);
		_exit(127);
	}
	if (pid < 0) {
		libsystem_unlock(&popen_lock);
		int e = (int)-pid;
		__syscall1(SYS_close, child_fd);
		fclose(fp);
		free(node);
		errno = e;
		return 0;
	}
	node->fp = fp;
	node->pid = (pid_t)pid;
	node->fd = parent_fd;
	node->next = popen_head;
	popen_head = node;
	libsystem_unlock(&popen_lock);
	__syscall1(SYS_close, child_fd);
	return fp;
}

int pclose(FILE *f)
{
	if (!f) {
		errno = EINVAL;
		return -1;
	}
	libsystem_lock(&popen_lock);
	struct popen_node **pp = &popen_head;
	struct popen_node *node = 0;
	while (*pp) {
		if ((*pp)->fp == f) {
			node = *pp;
			*pp = node->next;
			break;
		}
		pp = &(*pp)->next;
	}
	libsystem_unlock(&popen_lock);
	if (!node) {
		errno = ECHILD;
		return -1;
	}
	pid_t pid = node->pid;
	free(node);
	int cr = fclose(f);
	int st = 0;
	if (wait_child(pid, &st) < 0) return -1;
	return cr < 0 ? -1 : st;
}
