#!/usr/bin/env python3
# Host test: screen capture works with the PipeWire connection of the portal, without a daemon that the program can find
# itself. The daemon is a private one without devices, and nothing is captured.
# usage: python3 src/libpipewire/tests/screen_capture_remote_host.py [REPO_ROOT]

import os
import shutil
import subprocess
import sys
import tempfile
import time

root = sys.argv[1] if len(sys.argv) > 1 else os.path.abspath(
    os.path.join(os.path.dirname(__file__), '..', '..', '..'))

for tool in ("cc", "pkg-config", "pipewire"):
    if shutil.which(tool) is None:
        print(f"SKIP: {tool} is not installed")
        sys.exit(0)

PROBE = r"""
#include "pipe_client.h"
#include "screen_capture_backend.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); failures++; } } while (0)

static struct sockaddr_un name_of(const char *directory, const char *name)
{
	struct sockaddr_un address = { .sun_family = AF_UNIX };
	snprintf(address.sun_path, sizeof(address.sun_path), "%s/%s", directory, name);
	return address;
}

/* What the portal gives for OpenPipeWireRemote. */
static int open_remote(const char *directory)
{
	struct sockaddr_un address = name_of(directory, "pipewire-0");
	int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
	return connect(fd, (struct sockaddr *) &address, sizeof(address)) == 0 ? fd : -1;
}

/* A session bus that hangs up on everybody. */
static void *hang_up(void *listener)
{
	int fd;
	while ((fd = accept(*(int *) listener, NULL, NULL)) >= 0)
	{
		__atomic_add_fetch((int *) listener + 1, 1, __ATOMIC_SEQ_CST);
		close(fd);
	}
	return NULL;
}

/* How often it has been called, once the last call has been counted. */
static int calls(int *bus)
{
	usleep(100000);
	return __atomic_load_n(&bus[1], __ATOMIC_SEQ_CST);
}

int main(int argc, char **argv)
{
	int own;
	struct darling_pw_stream_config config = { .media = DARLING_PW_MEDIA_VIDEO, .capture = 1, .name = "test",
		.role = "Screen", .rgb_only = 1, .start_inactive = 1 };
	struct darling_pw_stream *streams[2] = { NULL, NULL };
	struct sockaddr_un address = name_of(argv[1], "bus");
	int bus[2] = { socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0), 0 };
	pthread_t thread;
	char variable[256];

	if (argc != 3 || bind(bus[0], (struct sockaddr *) &address, sizeof(address)) != 0 || listen(bus[0], 4) != 0)
		return 2;
	pthread_create(&thread, NULL, hang_up, bus);
	snprintf(variable, sizeof(variable), "unix:path=%s/bus", argv[1]);
	setenv("DBUS_SESSION_BUS_ADDRESS", variable, 1);

	/* libpipewire can ask the bus on its own (its real-time module does). */
	setenv("XDG_RUNTIME_DIR", argv[2], 1);
	CHECK(!darling_pw_can_connect());
	own = calls(bus);
	/* No daemon where it has to be: the portal is not asked. */
	CHECK(!darling_screen_capture_available());
	CHECK(calls(bus) == 2 * own);
	/* No place to look for one: the portal is asked. */
	unsetenv("XDG_RUNTIME_DIR");
	CHECK(!darling_screen_capture_available());
	CHECK(calls(bus) > 2 * own);

	/* The streams are on the portal's connections, two at the same time. */
	for (int i = 0; i < 2; i++)
		CHECK(darling_pw_stream_create(&config, open_remote(argv[1]), NULL, NULL, &streams[i]) == 0);
	for (int i = 0; i < 2 && streams[i]; i++)
	{
		for (int wait = 0; wait < 300 && darling_pw_stream_state(streams[i]) == DARLING_PW_STATE_CONNECTING; wait++)
			usleep(10000);
		CHECK(darling_pw_stream_state(streams[i]) == DARLING_PW_STATE_PAUSED);
		darling_pw_stream_destroy(streams[i]);
	}

	if (failures == 0)
		puts("PASS: screen capture through the portal's connection");
	return failures == 0 ? 0 : 1;
}
"""

with tempfile.TemporaryDirectory(prefix="screen-capture-remote-") as tmp:
    source = os.path.join(tmp, "probe.c")
    with open(source, "w") as f:
        f.write(PROBE)
    flags = subprocess.run(
        ["pkg-config", "--cflags", "--libs", "libpipewire-0.3", "dbus-1"],
        capture_output=True, text=True)
    if flags.returncode != 0:
        print("SKIP: PipeWire and D-Bus development files are not installed")
        sys.exit(0)
    build = subprocess.run([
        "cc", "-std=gnu11", "-Wall", "-D_GNU_SOURCE",
        f"-I{os.path.join(root, 'src/libpipewire/include')}",
        f"-I{os.path.join(root, 'src/libpipewire')}",
        f"-I{os.path.join(root, 'src/libdarlingdbus/include')}",
        source,
        os.path.join(root, "src/libpipewire/screen_capture_backend.c"),
        os.path.join(root, "src/libpipewire/screencast_portal.c"),
        os.path.join(root, "src/libpipewire/portal_common.c"),
        os.path.join(root, "src/libpipewire/pipe_client.c"),
        os.path.join(root, "src/libpipewire/pipe_audio_info.c"),
        os.path.join(root, "src/libdarlingdbus/darling_dbus.c"),
        *flags.stdout.split(), "-ldl", "-lpthread",
        "-o", os.path.join(tmp, "probe"),
    ], capture_output=True, text=True)
    if build.returncode != 0:
        print(build.stdout + build.stderr)
        sys.exit("FAIL: the screen capture remote probe does not build")

    empty = os.path.join(tmp, "empty")
    os.mkdir(empty)
    env = {key: value for key, value in os.environ.items() if not key.startswith("PIPEWIRE")}
    env.update(XDG_RUNTIME_DIR=tmp, DBUS_SESSION_BUS_ADDRESS="unix:path=" + empty + "/none")
    daemon = subprocess.Popen(["pipewire"], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        for _ in range(100):
            if os.path.exists(os.path.join(tmp, "pipewire-0")):
                break
            time.sleep(0.05)
        else:
            sys.exit("FAIL: the private PipeWire daemon did not start")
        run = subprocess.run([os.path.join(tmp, "probe"), tmp, empty], capture_output=True, text=True, env=env, timeout=60)
        sys.stdout.write(run.stdout + run.stderr)
        if run.returncode != 0:
            sys.exit(f"FAIL: screen capture remote regression (exit {run.returncode})")
    finally:
        daemon.terminate()
        daemon.wait()
