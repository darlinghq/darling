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
/* What the user shares, whether the sharing was stopped, and the state of the PipeWire streams. */
static struct darling_screencast_stream shared[2];
static uint32_t shared_count;
static atomic_int stopped, state = DARLING_PW_STATE_STREAMING;
static char object[2];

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
	stopped = 0;
	*out = answer == DARLING_SCREENCAST_OK ? (struct darling_screencast_session *) &object[0] : NULL;
	return answer;
}

void darling_screencast_session_destroy(struct darling_screencast_session *session) { }
int darling_screencast_session_take_fd(struct darling_screencast_session *session) { return stopped ? -1 : 100; }
int darling_screencast_session_ended(struct darling_screencast_session *session) { return stopped; }

const struct darling_screencast_stream *darling_screencast_session_streams(
	const struct darling_screencast_session *session, uint32_t *count)
{
	*count = shared_count;
	return shared;
}

int darling_pw_runtime_supports_hdr(void) { return 0; }
int darling_pw_stream_create(const struct darling_pw_stream_config *config, int fd,
	const struct darling_pw_stream_events *events, void *user_data, struct darling_pw_stream **out)
{
	*out = (struct darling_pw_stream *) &object[1];
	return 0;
}
void darling_pw_stream_destroy(struct darling_pw_stream *stream) { }
int darling_pw_stream_lock(struct darling_pw_stream *stream) { return 0; }
void darling_pw_stream_unlock(struct darling_pw_stream *stream) { }
int darling_pw_stream_wait(struct darling_pw_stream *stream, int timeout_ms) { return 0; }
int darling_pw_stream_wait_event(struct darling_pw_stream *stream, int timeout_ms) { usleep(1000); return 0; }
void darling_pw_stream_wake(struct darling_pw_stream *stream) { }
int darling_pw_stream_set_active(struct darling_pw_stream *stream, int active) { return 0; }
int darling_pw_stream_state(struct darling_pw_stream *stream) { return state; }
int darling_pw_stream_lend(struct darling_pw_stream *stream, struct darling_pw_lent_buffer *out) { return 0; }
int darling_pw_stream_lent_queue(struct darling_pw_stream *stream, const void *data, uint32_t bytes) { return 0; }
int darling_pw_stream_lent_read_plane(struct darling_pw_stream *stream, uint32_t plane, void *data, uint32_t bytes) { return -1; }
int darling_pw_stream_get_format(struct darling_pw_stream *stream, struct darling_pw_format *out) { return -1; }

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

static atomic_int errors;
static void on_error(int error, void *user_data) { errors++; }

/* The user stops the sharing: the stream ends with an error, and the next capture asks. */
static void stopped_sharing(void)
{
	const struct darling_screen_capture_callbacks callbacks = { .error = on_error };
	struct darling_screen_capture_stream *stream = NULL;

	dialogs = 0;
	answer = DARLING_SCREENCAST_OK;
	shared[0] = (struct darling_screencast_stream) { .node_id = 42, .source_type = DARLING_SCREENCAST_SOURCE_MONITOR,
		.width = 640, .height = 400, .has_position = 1 };
	shared_count = 1;
	for (int i = 1; i <= 2; i++)
	{
		CHECK(darling_screen_capture_open(0, 0, 640, 400, 0, 0, &callbacks, NULL, &stream) == 0);
		CHECK(dialogs == i);
		if (!stream)
			return;
		CHECK(darling_screen_capture_start(stream, 1) == 0);
		usleep(50000);
		CHECK(errors == i - 1);
		/* A pause alone is no end, the source may only change its format. */
		state = DARLING_PW_STATE_PAUSED;
		usleep(50000);
		CHECK(errors == i - 1);
		stopped = 1;
		usleep(50000);
		CHECK(errors == i);
		darling_screen_capture_close(stream);
		state = DARLING_PW_STATE_STREAMING;
	}
}

int main(void)
{
	refusal();
	shared_answer();
	stopped_sharing();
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
