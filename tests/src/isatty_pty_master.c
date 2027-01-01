// Copyright (C) 2026 Lubos Dolezel
//
// Both ends of a pseudo-terminal are terminals to isatty(), the master also while the slave is not open.
// The expectations are what macOS 26.7.3 does.
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <util.h>

static int failures;

static void expect(const char* what, int fd, int tty)
{
	const int ok = fd >= 0 && isatty(fd) == tty;
	printf("%s %s\n", ok ? "ok" : "FAIL", what);
	failures += !ok;
}

int main(void)
{
	int master = posix_openpt(O_RDWR | O_NOCTTY);
	if (master < 0 || grantpt(master) != 0 || unlockpt(master) != 0)
		return 1;
	expect("master before the slave is opened", master, 1);
	expect("slave", open(ptsname(master), O_RDWR | O_NOCTTY), 1);
	expect("master", master, 1);
	int other = -1, otherSlave = -1;
	if (openpty(&other, &otherSlave, NULL, NULL, NULL) != 0)
		return 1;
	expect("openpty() master", other, 1);
	expect("/dev/null", open("/dev/null", O_RDWR), 0);
	printf(failures ? "FAILED\n" : "PASS\n");
	return failures != 0;
}
