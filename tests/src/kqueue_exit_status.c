// Copyright (C) 2026 Lubos Dolezel
//
// EVFILT_PROC with NOTE_EXITSTATUS (kqueue(2)): the exit event of a child carries
// its wait status in data, and a listener that did not ask for it gets data 0.
// Prints OK, or the failures with a non-zero exit status.
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/event.h>
#include <sys/wait.h>
#include <unistd.h>

static int failures;

// Starts a child that waits to be told to go and then ends with end(), watches it
// with `notes` and returns the event.
static struct kevent watch(unsigned int notes, void (*end)(void))
{
	int fds[2];
	char c = 0;
	struct kevent change, event = {0};
	struct timespec timeout = {10, 0};

	if (pipe(fds))
		exit(2);
	pid_t pid = fork();
	if (pid < 0)
		exit(2);
	if (pid == 0) {
		read(fds[0], &c, 1);
		end();
		_exit(99);
	}
	int kq = kqueue();
	EV_SET(&change, pid, EVFILT_PROC, EV_ADD, notes, 0, NULL);
	if (kevent(kq, &change, 1, NULL, 0, NULL)) {
		perror("kevent");
		exit(2);
	}
	write(fds[1], &c, 1);
	if (kevent(kq, NULL, 0, &event, 1, &timeout) != 1) {
		printf("FAIL: no event\n");
		failures++;
	}
	waitpid(pid, NULL, 0);
	close(kq);
	close(fds[0]);
	close(fds[1]);
	return event;
}

static void exit_three(void) { _exit(3); }
static void raise_usr1(void) { raise(SIGUSR1); }

static void check(const char* what, struct kevent event, unsigned int flags, long data)
{
	if ((event.fflags & (NOTE_EXIT | NOTE_EXITSTATUS)) != flags || event.data != data) {
		printf("FAIL: %s: fflags %#x, data %#lx; expected %#x, %#lx\n", what, event.fflags, (long)event.data, flags, data);
		failures++;
	}
}

int main(void)
{
	check("exit(3)", watch(NOTE_EXIT | NOTE_EXITSTATUS, exit_three), NOTE_EXIT | NOTE_EXITSTATUS, 3 << 8);
	check("SIGUSR1", watch(NOTE_EXIT | NOTE_EXITSTATUS, raise_usr1), NOTE_EXIT | NOTE_EXITSTATUS, SIGUSR1);
	check("exit(3), status not asked for", watch(NOTE_EXIT, exit_three), NOTE_EXIT, 0);
	if (!failures)
		printf("OK\n");
	return failures != 0;
}
