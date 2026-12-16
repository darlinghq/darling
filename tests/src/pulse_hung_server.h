// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The sound server of a test of the audio libraries that has gone wrong in one of two ways, for the tests that check that no call of the
// audio libraries waits for ever for it (coreaudio_pulse_hung_server.c, sound_manager_pulse_hung_server.c).
//
//   hung    a PulseAudio native socket that takes connections and never answers: the connection is made, the server never reads
//           or replies, as a server that has stopped working (the listening socket is held open and nothing accepts)
//   refused a native socket that exists, with no server behind it: connect fails with ECONNREFUSED
//
// The sound libraries read the environment of the process as it was started, so the process makes the socket, points PulseAudio and
// PipeWire at it (or away from where they would look) and starts itself again; the listening socket stays open across exec. The caller
// gives the mode as its first argument, as either word.
#include <errno.h>
#include <mach-o/dyld.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/un.h>
#include <unistd.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); fflush(stdout); g_failures++; } } while (0)

static double now_seconds(void)
{
	struct timeval tv;
	gettimeofday(&tv, NULL);
	return tv.tv_sec + tv.tv_usec / 1000000.0;
}

static void* watchdogThread(void* arg)
{
	sleep((unsigned) (long) arg);
	printf("FAIL: a call has not come back in time (it waits for the sound server for ever)\n");
	fflush(stdout);
	_exit(1);
	return NULL;
}

// Ends the process with a failure if the test has not finished in the given number of seconds.
static void startWatchdog(unsigned seconds)
{
	pthread_t thread;
	pthread_create(&thread, NULL, watchdogThread, (void*) (long) seconds);
}

// Returns the mode when the process has the environment of the test, otherwise starts itself again with it (and does not return).
static const char* pulseTestEnvironment(int argc, char** argv)
{
	const char* mode = argc > 1 ? argv[1] : NULL;

	if (!mode || (strcmp(mode, "hung") && strcmp(mode, "refused")))
	{
		printf("FAIL: the first argument is hung or refused\n");
		exit(1);
	}
	if (getenv("DARLING_TEST_PULSE_SERVER_SOCKET"))
		return mode;

	// The host libraries (libpulse) see the file system of the host, not the one of the guest: the socket is made through the guest's
	// view of the host root, and the server is named by its path on the host.
	char dir[] = "/Volumes/SystemRoot/tmp/darling-pulse-test-XXXXXX";
	char path[4096];
	char exe[4096];
	uint32_t exeSize = sizeof(exe);
	struct sockaddr_un address;

	if (!mkdtemp(dir))
	{
		printf("FAIL: mkdtemp: %s\n", strerror(errno));
		exit(1);
	}
	snprintf(path, sizeof(path), "%s/native", dir);
	memset(&address, 0, sizeof(address));
	address.sun_family = AF_UNIX;
	strncpy(address.sun_path, path, sizeof(address.sun_path) - 1);

	int sock = socket(AF_UNIX, SOCK_STREAM, 0);
	if (sock < 0 || bind(sock, (struct sockaddr*) &address, sizeof(address)) != 0)
	{
		printf("FAIL: the test socket: %s\n", strerror(errno));
		exit(1);
	}
	if (!strcmp(mode, "hung"))
	{
		if (listen(sock, 16) != 0)
		{
			printf("FAIL: listen: %s\n", strerror(errno));
			exit(1);
		}
	}
	else
		close(sock); // the socket file stays, with nothing that listens

	setenv("DARLING_TEST_PULSE_SERVER_SOCKET", path, 1);
	setenv("XDG_RUNTIME_DIR", "/nonexistent-darling-test", 1);
	setenv("PIPEWIRE_RUNTIME_DIR", "/nonexistent-darling-test", 1);
	setenv("PIPEWIRE_REMOTE", "/nonexistent-darling-test/pipewire-0", 1);
	setenv("PULSE_RUNTIME_PATH", "/nonexistent-darling-test", 1);
	char server[4200];
	snprintf(server, sizeof(server), "unix:%s", path + strlen("/Volumes/SystemRoot"));
	setenv("PULSE_SERVER", server, 1);
	if (_NSGetExecutablePath(exe, &exeSize) != 0)
	{
		printf("FAIL: no path of the executable\n");
		exit(1);
	}
	execv(exe, (char* []) { exe, (char*) mode, NULL });
	printf("FAIL: execv: %s\n", strerror(errno));
	exit(1);
}

static void pulseTestCleanup(void)
{
	const char* path = getenv("DARLING_TEST_PULSE_SERVER_SOCKET");
	char dir[4096];

	if (!path)
		return;
	unlink(path);
	snprintf(dir, sizeof(dir), "%s", path);
	*strrchr(dir, '/') = 0;
	rmdir(dir);
}
