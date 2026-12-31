#!/usr/bin/env python3
# Host test: what the capture backend does with the user's answers. The portal's session and the PipeWire client are
# stand-ins in the probe, so no bus and no daemon is needed.
# usage: python3 src/libpipewire/tests/screen_capture_answers_host.py [REPO_ROOT]

import os
import shutil
import subprocess
import sys
import tempfile

root = sys.argv[1] if len(sys.argv) > 1 else os.path.abspath(
    os.path.join(os.path.dirname(__file__), '..', '..', '..'))

for tool in ("cc", "pkg-config"):
    if shutil.which(tool) is None:
        print(f"SKIP: {tool} is not installed")
        sys.exit(0)

PROBE = r"""
#include "pipe_client.h"
#include "screen_capture_backend.h"
#include "screencast_portal.h"
#include <darling_dbus.h>
#include <errno.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); failures++; } } while (0)

/* The stand-ins: `answer` is what the next dialogs give, `dialogs` counts them. While `open` they wait. */
static int answer;
static atomic_int dialogs, open;

const struct darling_dbus *darling_dbus_get(unsigned int flags) { static struct darling_dbus dbus; return &dbus; }
int darling_pw_can_connect(void) { return 1; }

int darling_screencast_portal_properties(const struct darling_screencast_portal_api *api, uint32_t *sources,
	uint32_t *cursors, uint32_t *version)
{
	if (sources)
		*sources = DARLING_SCREENCAST_SOURCE_MONITOR;
	if (cursors)
		*cursors = DARLING_SCREENCAST_CURSOR_HIDDEN | DARLING_SCREENCAST_CURSOR_EMBEDDED;
	return DARLING_SCREENCAST_OK;
}

int darling_screencast_session_create(const struct darling_screencast_portal_api *api,
	const struct darling_screencast_config *config, struct darling_screencast_session **out)
{
	dialogs++;
	while (open)
		usleep(1000);
	return answer;
}

const struct darling_screencast_stream *darling_screencast_session_streams(
	const struct darling_screencast_session *session, uint32_t *count)
{
	*count = 0;
	return NULL;
}

/* Only the user's no is a refusal. */
static void refusal(void)
{
	answer = DARLING_SCREENCAST_CANCELLED;
	CHECK(darling_screen_capture_request_access() == -EACCES);
	answer = DARLING_SCREENCAST_DENIED; /* the dialog ended in another way */
	CHECK(darling_screen_capture_request_access() == -EIO);
	answer = DARLING_SCREENCAST_NOT_AVAILABLE;
	CHECK(darling_screen_capture_request_access() == -ENODEV);
	CHECK(dialogs == 3);
}

static void *ask(void *result)
{
	*(int *) result = darling_screen_capture_request_access();
	return NULL;
}

/* Captures that were asked for while the dialog was open get its answer. */
static void shared_answer(void)
{
	pthread_t threads[8];
	int results[8];

	dialogs = 0;
	answer = DARLING_SCREENCAST_CANCELLED;
	open = 1;
	for (int i = 0; i < 8; i++)
		pthread_create(&threads[i], NULL, ask, &results[i]);
	usleep(300000);
	open = 0;
	for (int i = 0; i < 8; i++)
	{
		pthread_join(threads[i], NULL);
		CHECK(results[i] == -EACCES);
	}
	CHECK(dialogs == 1);
}

int main(void)
{
	refusal();
	shared_answer();
	if (failures == 0)
		puts("PASS: the user's answers");
	return failures != 0;
}
"""

with tempfile.TemporaryDirectory(prefix="screen-capture-answers-") as tmp:
    source = os.path.join(tmp, "probe.c")
    with open(source, "w") as f:
        f.write(PROBE)
    flags = subprocess.run(["pkg-config", "--cflags", "libpipewire-0.3", "dbus-1"], capture_output=True, text=True)
    if flags.returncode != 0:
        print("SKIP: PipeWire and D-Bus development files are not installed")
        sys.exit(0)
    build = subprocess.run([
        "cc", "-std=gnu11", "-Wall", "-D_GNU_SOURCE", "-Wno-misleading-indentation", "-ffunction-sections", "-Wl,--gc-sections",
        f"-I{os.path.join(root, 'src/libpipewire/include')}",
        f"-I{os.path.join(root, 'src/libdarlingdbus/include')}",
        *flags.stdout.split(), source, os.path.join(root, "src/libpipewire/screen_capture_backend.c"),
        "-lpthread", "-o", os.path.join(tmp, "probe"),
    ], capture_output=True, text=True)
    if build.returncode != 0:
        print(build.stdout + build.stderr)
        sys.exit("FAIL: the screen capture answers probe does not build")
    run = subprocess.run([os.path.join(tmp, "probe")], capture_output=True, text=True, timeout=60)
    sys.stdout.write(run.stdout + run.stderr)
    if run.returncode != 0:
        sys.exit(f"FAIL: screen capture answers (exit {run.returncode})")
