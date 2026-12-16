// Copyright (C) 2026 Lubos Dolezel
//
// The plain select symbol: programs built before Mac OS X 10.5 bind _select, not the select$DARWIN_EXTSN variant that the
// headers of later releases name. This program binds the plain symbol and checks select(2) as documented: the count of
// ready descriptors, the sets left with only the ready ones, and a timeout that expires with no descriptor ready.
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/select.h>
#include <sys/time.h>
#include <unistd.h>

extern int plain_select(int, fd_set *, fd_set *, fd_set *, struct timeval *) __asm("_select");

static int failures;

static void expect(const char *what, int ok)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failures++;
}

int main(void)
{
	int fds[2];
	fd_set readable, writable;
	struct timeval none = { 0, 0 };
	struct timeval shortWait = { 0, 50000 };

	if (pipe(fds) != 0) {
		printf("FAIL: pipe\n");
		return 1;
	}

	FD_ZERO(&readable);
	FD_SET(fds[0], &readable);
	expect("an empty pipe is not readable", plain_select(fds[0] + 1, &readable, NULL, NULL, &none) == 0);
	expect("the set is cleared when nothing is ready", !FD_ISSET(fds[0], &readable));

	FD_ZERO(&readable);
	FD_SET(fds[0], &readable);
	expect("the timeout expires with nothing ready", plain_select(fds[0] + 1, &readable, NULL, NULL, &shortWait) == 0);

	expect("write", write(fds[1], "x", 1) == 1);
	FD_ZERO(&readable);
	FD_ZERO(&writable);
	FD_SET(fds[0], &readable);
	FD_SET(fds[1], &writable);
	int ready = plain_select((fds[0] > fds[1] ? fds[0] : fds[1]) + 1, &readable, &writable, NULL, &none);
	expect("the readable and the writable descriptor are counted", ready == 2);
	expect("the pipe is readable", FD_ISSET(fds[0], &readable));
	expect("the pipe is writable", FD_ISSET(fds[1], &writable));

	FD_ZERO(&readable);
	FD_SET(fds[1], &readable);
	FD_SET(fds[0], &readable);
	expect("only the ready descriptor stays in the set",
		plain_select(fds[1] + 1, &readable, NULL, NULL, &none) == 1 && FD_ISSET(fds[0], &readable) && !FD_ISSET(fds[1], &readable));

	close(fds[0]);
	FD_ZERO(&readable);
	FD_SET(fds[0], &readable);
	errno = 0;
	int bad = plain_select(fds[0] + 1, &readable, NULL, NULL, &none);
	expect("a descriptor that is not open fails with EBADF", bad == -1 && errno == EBADF);

	close(fds[1]);
	printf("%s, %d failures\n", failures ? "FAIL" : "PASS", failures);
	return failures ? 1 : 0;
}
