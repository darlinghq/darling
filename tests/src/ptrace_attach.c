// Copyright (C) 2026 Lubos Dolezel
//
// ptrace() of a child: attach, wait for the stop, continue, a signal that stops it again, detach and kill. Then of
// a process that is not a child: attach, continue (nothing to wait for while it runs), kill and wait for it.
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/types.h>
#include <sys/ptrace.h>
#include <sys/wait.h>
#include <unistd.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s (%s)\n", __LINE__, #cond, strerror(errno)); g_failures++; } } while (0)

// a handler keeps the child alive when the signal reaches it
static void on_usr1(int sig)
{
}

static pid_t spawn(int fromChild[2])
{
	pid_t child = fork();

	if (child == 0)
	{
		char byte = 0;

		signal(SIGUSR1, on_usr1);
		write(fromChild[1], &byte, 1);
		// not for ever: a failed test must not leave it behind
		for (int i = 0; i < 2000; i++)
			usleep(10000);
		_exit(0);
	}
	return child;
}

// the tracer waits for a tracee that is not its child
static void attach_to_non_child(void)
{
	int fromChild[2], fromParent[2], status = 0;
	pid_t parent, other = 0;
	char byte;

	CHECK(pipe(fromChild) == 0);
	CHECK(pipe(fromParent) == 0);
	parent = fork();
	if (parent == 0)
	{
		pid_t grandchild = spawn(fromChild);

		write(fromParent[1], &grandchild, sizeof(grandchild));
		// does not wait for its child, so the tracer can still read how it ended
		for (int i = 0; i < 1000; i++)
			usleep(10000);
		_exit(0);
	}

	CHECK(read(fromParent[0], &other, sizeof(other)) == sizeof(other));
	CHECK(read(fromChild[0], &byte, 1) == 1);
	CHECK(other > 0);

	CHECK(ptrace(PT_ATTACHEXC, other, 0, 0) == 0);
	CHECK(waitpid(other, &status, 0) == other);
	CHECK(WIFSTOPPED(status));
	CHECK(ptrace(PT_CONTINUE, other, (caddr_t) 1, 0) == 0);
	// it runs: nothing to report
	CHECK(waitpid(other, &status, WNOHANG) == 0);
	CHECK(ptrace(PT_KILL, other, 0, 0) == 0);
	CHECK(waitpid(other, &status, 0) == other);
	printf("non-child ended with status 0x%x\n", status);
	CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGKILL);

	kill(parent, SIGKILL);
	waitpid(parent, &status, 0);
}

int main(void)
{
	int fromChild[2], status = 0;
	char byte;
	pid_t child;

	setvbuf(stdout, NULL, _IONBF, 0);
	alarm(30);
	CHECK(pipe(fromChild) == 0);
	child = spawn(fromChild);
	CHECK(child > 0);
	CHECK(read(fromChild[0], &byte, 1) == 1);

	CHECK(ptrace(PT_ATTACHEXC, child, 0, 0) == 0);
	CHECK(waitpid(child, &status, 0) == child);
	CHECK(WIFSTOPPED(status));
	printf("stopped by %d after attach\n", WSTOPSIG(status));

	CHECK(ptrace(PT_CONTINUE, child, (caddr_t) 1, 0) == 0);
	CHECK(waitpid(child, &status, WNOHANG) == 0);
	usleep(300000);

	CHECK(kill(child, SIGUSR1) == 0);
	CHECK(waitpid(child, &status, 0) == child);
	CHECK(WIFSTOPPED(status) && WSTOPSIG(status) == SIGUSR1);
	usleep(300000);

	CHECK(ptrace(PT_CONTINUE, child, (caddr_t) 1, 0) == 0);
	CHECK(ptrace(PT_DETACH, child, 0, 0) == 0);
	usleep(100000);
	CHECK(waitpid(child, &status, WNOHANG) == 0);
	CHECK(kill(child, SIGKILL) == 0);
	CHECK(waitpid(child, &status, 0) == child);
	CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGKILL);

	attach_to_non_child();

	// no such process
	errno = 0;
	CHECK(ptrace(PT_ATTACHEXC, 999999, 0, 0) == -1);
	CHECK(errno == ESRCH);

	printf(g_failures ? "FAILED: %d\n" : "PASS ptrace_attach\n", g_failures);
	return g_failures != 0;
}
