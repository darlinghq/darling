// Copyright (C) 2026 Lubos Dolezel
//
// Which work intervals a program without the work-interval entitlement may
// create. CA_CLIENT needs no entitlement and takes no UNRESTRICTED flag; other
// types have to be UNRESTRICTED. As observed on macOS 26.7.3 (x86_64); arm64
// macOS 27.3 differs only in refusing the two CA_CLIENT auto join cases.
// Prints OK, or the failures with a non-zero exit status.
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

typedef struct work_interval* work_interval_t;
int work_interval_create(work_interval_t*, uint32_t);
int work_interval_destroy(work_interval_t);

int main(void)
{
	static const struct { uint32_t flags; int error; } cases[] = {
		{0x30000000, 0},      // CA_CLIENT
		{0x30000001, 0},      // CA_CLIENT, joinable
		{0x30000004, EINVAL}, // CA_CLIENT, unrestricted
		{0x30000008, 0},      // CA_CLIENT, auto join
		{0x30000010, 0},      // CA_CLIENT, deferred finish
		{0x00000000, EPERM},  // default
		{0x10000000, EPERM},  // CoreAudio
		{0x20000000, EPERM},  // CoreAnimation
		{0x00000006, 0},      // default, unrestricted, group
		{0x1000001f, 0},      // CoreAudio as AudioWorkIntervalCreate asks for it
	};
	int failures = 0;

	for (unsigned i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
		// one process each: an interval that is not joinable belongs to the thread that made it
		pid_t pid = fork();
		if (pid < 0)
			return 2;
		if (pid == 0) {
			work_interval_t interval;
			int error = work_interval_create(&interval, cases[i].flags) ? errno : 0;
			if (error != cases[i].error)
				printf("FAIL: flags %#x: error %d, expected %d\n", cases[i].flags, error, cases[i].error);
			else if (!error && work_interval_destroy(interval))
				printf("FAIL: flags %#x: destroy: error %d\n", cases[i].flags, errno);
			else
				_exit(0);
			fflush(stdout);
			_exit(1);
		}
		int status;
		if (waitpid(pid, &status, 0) != pid || !WIFEXITED(status) || WEXITSTATUS(status))
			failures++;
	}
	if (!failures)
		printf("OK\n");
	return failures != 0;
}
