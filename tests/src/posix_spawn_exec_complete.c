// Copyright (C) 2026 Lubos Dolezel
//
// posix_spawn() returns once the new program has replaced the child, as on
// macOS (observed on macOS 26.7.3, x86_64):
// - the PID version the parent reads for the child right after posix_spawn()
//   (proc_pidinfo PROC_PIDUNIQIDENTIFIERINFO) is the one the new program has
//   in its own audit token;
// - an EVFILT_PROC watch with NOTE_EXEC added right after posix_spawn() sees
//   no exec, only the exit.
// Control: a child made with fork() that calls execve() after the watch is
// added reports NOTE_EXEC, so the watch itself works.
//
// The same program runs on macOS. Prints PASS and exits 0 on success.
#include <libproc.h>
#include <mach/mach.h>
#include <spawn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/event.h>
#include <sys/proc_info.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;
static int failures;

// PROC_PIDUNIQIDENTIFIERINFO is not in the public SDK; layout from XNU's open-source sys/proc_info.h
#define TEST_PIDUNIQIDENTIFIERINFO 17
struct test_uniqidentifierinfo {
	uint8_t p_uuid[16];
	uint64_t p_uniqueid;
	uint64_t p_puniqueid;
	int32_t p_idversion;
	uint32_t p_reserve2;
	uint64_t p_reserve3;
	uint64_t p_reserve4;
};

static int own_version(void)
{
	audit_token_t token;
	mach_msg_type_number_t count = TASK_AUDIT_TOKEN_COUNT;
	if (task_info(mach_task_self(), TASK_AUDIT_TOKEN, (task_info_t)&token, &count) != KERN_SUCCESS)
		return -1;
	// val[7] holds the PID version (audit_token_to_pidversion() in libbsm)
	return (int)token.val[7];
}

static int version_of(pid_t pid)
{
	struct test_uniqidentifierinfo info;
	if (proc_pidinfo(pid, TEST_PIDUNIQIDENTIFIERINFO, 0, &info, sizeof(info)) != sizeof(info))
		return -1;
	return info.p_idversion;
}

// The events seen for pid until it exits (NOTE_EXEC and NOTE_EXIT bits).
static unsigned watch_until_exit(int kq)
{
	unsigned seen = 0;
	struct timespec timeout = { 10, 0 };
	struct kevent ev;
	while (!(seen & NOTE_EXIT))
	{
		int n = kevent(kq, NULL, 0, &ev, 1, &timeout);
		if (n <= 0)
		{
			printf("FAIL: no exit event within 10 s\n");
			failures++;
			break;
		}
		seen |= ev.fflags & (NOTE_EXEC | NOTE_EXIT);
	}
	return seen;
}

static int add_watch(pid_t pid)
{
	int kq = kqueue();
	struct kevent ev;
	EV_SET(&ev, pid, EVFILT_PROC, EV_ADD | EV_ENABLE, NOTE_EXEC | NOTE_EXIT, 0, NULL);
	if (kq < 0 || kevent(kq, &ev, 1, NULL, 0, NULL) != 0)
	{
		perror("kevent");
		failures++;
		return -1;
	}
	return kq;
}

static void test_posix_spawn(const char* self)
{
	int fds[2];
	if (pipe(fds) != 0)
	{
		perror("pipe");
		failures++;
		return;
	}
	char fd_arg[16];
	snprintf(fd_arg, sizeof(fd_arg), "%d", fds[1]);
	char* args[] = { (char*)self, "child", fd_arg, NULL };

	pid_t pid;
	int err = posix_spawn(&pid, self, NULL, NULL, args, environ);
	if (err != 0)
	{
		printf("FAIL: posix_spawn: %s\n", strerror(err));
		failures++;
		return;
	}
	int parent_view = version_of(pid);
	int kq = add_watch(pid);
	close(fds[1]);

	int child_view = -1;
	if (read(fds[0], &child_view, sizeof(child_view)) != sizeof(child_view))
		child_view = -1;
	close(fds[0]);

	unsigned seen = kq >= 0 ? watch_until_exit(kq) : 0;
	int status;
	waitpid(pid, &status, 0);

	if (parent_view != child_view || child_view == -1)
	{
		printf("FAIL: the parent read PID version %d right after posix_spawn, the new program has %d\n", parent_view, child_view);
		failures++;
	}
	if (seen & NOTE_EXEC)
	{
		printf("FAIL: a watch added after posix_spawn returned saw NOTE_EXEC\n");
		failures++;
	}
	if (!(seen & NOTE_EXIT))
	{
		printf("FAIL: no NOTE_EXIT for the spawned child\n");
		failures++;
	}
}

static void test_fork_exec_control(const char* self)
{
	int go[2];
	if (pipe(go) != 0)
	{
		perror("pipe");
		failures++;
		return;
	}
	pid_t pid = fork();
	if (pid == 0)
	{
		char c;
		close(go[1]);
		if (read(go[0], &c, 1) != 1)
			_exit(1);
		char* args[] = { (char*)self, "child", "-1", NULL };
		execve(self, args, environ);
		_exit(127);
	}
	close(go[0]);
	int kq = add_watch(pid);
	if (write(go[1], "x", 1) != 1)
		failures++;
	close(go[1]);

	unsigned seen = kq >= 0 ? watch_until_exit(kq) : 0;
	int status;
	waitpid(pid, &status, 0);
	if (!(seen & NOTE_EXEC))
	{
		printf("FAIL: control: a watch added before execve() saw no NOTE_EXEC\n");
		failures++;
	}
}

int main(int argc, char** argv)
{
	if (argc > 2 && strcmp(argv[1], "child") == 0)
	{
		int fd = atoi(argv[2]);
		int v = own_version();
		if (fd >= 0)
		{
			if (write(fd, &v, sizeof(v)) != sizeof(v))
				return 1;
			close(fd);
		}
		usleep(300000);
		return 0;
	}

	for (int i = 0; i < 5; i++)
		test_posix_spawn(argv[0]);
	test_fork_exec_control(argv[0]);

	if (failures)
	{
		printf("FAIL (%d)\n", failures);
		return 1;
	}
	printf("PASS\n");
	return 0;
}
