// Copyright (C) 2026 Lubos Dolezel
// memorystatus_control(2) (syscall 440) for an unprivileged process: macOS fails every command with EPERM, except the
// freezability queries, which need no privilege (black-box observation on macOS 26.7.3). Darling has no jetsam or
// freezer bookkeeping, so for those queries it only has to fail quietly. Run as an unprivileged user.
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <unistd.h>

extern int memorystatus_control(uint32_t command, int32_t pid, uint32_t flags, void *buffer, size_t buffersize);

static int failures;

static void expect_eperm(const char *what, uint32_t command, int32_t pid, void *buffer, size_t size)
{
	errno = 0;
	int result = memorystatus_control(command, pid, 0, buffer, size);
	if (result != -1 || errno != EPERM) {
		printf("FAIL: %s: result %d, errno %d\n", what, result, errno);
		failures++;
	}
}

int main(void)
{
	char entry[64];

	if (geteuid() == 0) {
		printf("SKIP: needs an unprivileged user\n");
		return 0;
	}
	// MEMORYSTATUS_CMD_GET_PRIORITY_LIST, as top asks for one process
	expect_eperm("priority of one process", 1, getpid(), entry, sizeof(entry));
	expect_eperm("size of the priority list", 1, 0, NULL, 0);
	// MEMORYSTATUS_CMD_GET_PRESSURE_STATUS
	expect_eperm("pressure status", 4, 0, NULL, 0);
	expect_eperm("unknown command", 9999, 0, NULL, 0);

	// MEMORYSTATUS_CMD_GET_PROCESS_IS_FREEZABLE
	errno = 0;
	if (memorystatus_control(19, getpid(), 0, NULL, 0) != -1 || errno == EPERM) {
		printf("FAIL: freezability query: errno %d\n", errno);
		failures++;
	}

	printf(failures ? "FAILED (%d)\n" : "PASSED\n", failures);
	return failures != 0;
}
