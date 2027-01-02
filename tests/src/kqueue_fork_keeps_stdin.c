// Copyright (C) 2026 Lubos Dolezel
//
// A forked child does not get the parent's kqueues. Closing them in the child must not close any
// descriptor of the program's: whatever is registered, descriptor 0 is still open there.
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/event.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>
#include <mach/mach.h>

static int failures;

static void forked(const char* what, int ident, short filter, unsigned int fflags, long data)
{
	int kq = kqueue();
	struct kevent change;
	EV_SET(&change, ident, filter, EV_ADD, fflags, data, NULL);
	if (kevent(kq, &change, 1, NULL, 0, NULL) != 0)
	{
		printf("FAIL %s: not registered: %s\n", what, strerror(errno));
		failures++;
		close(kq);
		return;
	}
	pid_t pid = fork();
	if (pid == 0)
		_exit(fcntl(0, F_GETFD) < 0);
	int status = 0;
	waitpid(pid, &status, 0);
	const int ok = WIFEXITED(status) && WEXITSTATUS(status) == 0;
	printf("%s %s\n", ok ? "ok" : "FAIL", what);
	failures += !ok;
	close(kq);
}

int main(void)
{
	char path[] = "/tmp/kqfork.XXXXXX";
	int file = mkstemp(path);
	int ends[2], pair[2];
	if (fcntl(0, F_GETFD) < 0 && open("/dev/null", O_RDONLY) != 0)
		return 1;
	if (file < 0 || pipe(ends) != 0 || socketpair(AF_UNIX, SOCK_STREAM, 0, pair) != 0)
		return 1;
	mach_port_t port = MACH_PORT_NULL, set = MACH_PORT_NULL;
	mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &port);
	mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_PORT_SET, &set);
	pid_t sleeper = fork();
	if (sleeper == 0)
	{
		pause();
		_exit(0);
	}

	forked("EVFILT_VNODE", file, EVFILT_VNODE, NOTE_WRITE, 0);
	forked("EVFILT_READ, file", file, EVFILT_READ, 0, 0);
	forked("EVFILT_READ, pipe", ends[0], EVFILT_READ, 0, 0);
	forked("EVFILT_READ, socket", pair[0], EVFILT_READ, 0, 0);
	forked("EVFILT_WRITE, file", file, EVFILT_WRITE, 0, 0);
	forked("EVFILT_WRITE, pipe", ends[1], EVFILT_WRITE, 0, 0);
	forked("EVFILT_WRITE, socket", pair[0], EVFILT_WRITE, 0, 0);
	forked("EVFILT_TIMER", 1, EVFILT_TIMER, 0, 100000);
	forked("EVFILT_USER", 1, EVFILT_USER, 0, 0);
	forked("EVFILT_SIGNAL", SIGUSR1, EVFILT_SIGNAL, 0, 0);
	forked("EVFILT_PROC", sleeper, EVFILT_PROC, NOTE_EXIT, 0);
	forked("EVFILT_MACHPORT", set, EVFILT_MACHPORT, 0, 0);

	kill(sleeper, SIGKILL);
	unlink(path);
	printf(failures ? "FAILED\n" : "PASS\n");
	return failures != 0;
}
