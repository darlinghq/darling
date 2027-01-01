#!/usr/bin/env python3
# Host test: what a capture stream tells about the place of its picture is what the portal told. The portal's session and
# the PipeWire client are stand-ins in the probe, so no bus and no daemon is needed.
# usage: python3 src/libpipewire/tests/screen_capture_place_host.py [REPO_ROOT]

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
#include <stdio.h>
#include <unistd.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); failures++; } } while (0)

/* The stand-ins. */
static struct darling_screencast_stream shared;
static char object[2];

const struct darling_dbus *darling_dbus_get(unsigned int flags) { static struct darling_dbus dbus; return &dbus; }
int darling_pw_can_connect(void) { return 1; }
int darling_pw_runtime_supports_hdr(void) { return 0; }

int darling_screencast_portal_properties(const struct darling_screencast_portal_api *api, uint32_t *sources,
	uint32_t *cursors, uint32_t *version)
{
	*sources = DARLING_SCREENCAST_SOURCE_MONITOR;
	*cursors = DARLING_SCREENCAST_CURSOR_HIDDEN;
	return DARLING_SCREENCAST_OK;
}

int darling_screencast_session_create(const struct darling_screencast_portal_api *api,
	const struct darling_screencast_config *config, struct darling_screencast_session **out)
{
	*out = (struct darling_screencast_session *) &object[0];
	return DARLING_SCREENCAST_OK;
}

void darling_screencast_session_destroy(struct darling_screencast_session *session) { }
int darling_screencast_session_take_fd(struct darling_screencast_session *session) { return dup(0); }
int darling_screencast_session_ended(struct darling_screencast_session *session) { return 0; }

const struct darling_screencast_stream *darling_screencast_session_streams(
	const struct darling_screencast_session *session, uint32_t *count)
{
	*count = 1;
	return &shared;
}

int darling_pw_stream_create(const struct darling_pw_stream_config *config, int fd,
	const struct darling_pw_stream_events *events, void *user_data, struct darling_pw_stream **out)
{
	close(fd);
	*out = (struct darling_pw_stream *) &object[1];
	return 0;
}

void darling_pw_stream_destroy(struct darling_pw_stream *stream) { }
int darling_pw_stream_lock(struct darling_pw_stream *stream) { return -1; }
void darling_pw_stream_unlock(struct darling_pw_stream *stream) { }
int darling_pw_stream_wait(struct darling_pw_stream *stream, int timeout_ms) { return 0; }
int darling_pw_stream_wait_event(struct darling_pw_stream *stream, int timeout_ms) { usleep(1000); return 0; }
void darling_pw_stream_wake(struct darling_pw_stream *stream) { }
int darling_pw_stream_set_active(struct darling_pw_stream *stream, int active) { return 0; }
int darling_pw_stream_state(struct darling_pw_stream *stream) { return DARLING_PW_STATE_PAUSED; }
int darling_pw_stream_lend(struct darling_pw_stream *stream, struct darling_pw_lent_buffer *out) { return 0; }
int darling_pw_stream_lent_queue(struct darling_pw_stream *stream, const void *data, uint32_t bytes) { return 0; }
int darling_pw_stream_lent_read_plane(struct darling_pw_stream *stream, uint32_t plane, void *data, uint32_t bytes) { return -1; }
int darling_pw_stream_get_format(struct darling_pw_stream *stream, struct darling_pw_format *format) { return -1; }

static void check(struct darling_screencast_stream told, int placed, int32_t x, int32_t y, uint32_t width, uint32_t height)
{
	const struct darling_screen_capture_callbacks callbacks = { 0 };
	struct darling_screen_capture_stream *stream = NULL;
	int32_t left = 7, top = 7;
	uint32_t wide = 7, high = 7;

	shared = told;
	CHECK(darling_screen_capture_open_display(0, 0, 640, 400, 1, 0, 0, &callbacks, NULL, &stream) == 0);
	if (!stream)
		return;
	CHECK(!darling_screen_capture_place(stream, &left, &top, &wide, &high) == !placed);
	CHECK(left == x && top == y && wide == width && high == height);
	darling_screen_capture_close(stream);
}

int main(void)
{
	check((struct darling_screencast_stream) { .node_id = 1, .has_position = 1, .x = -640, .y = 200, .width = 1920,
		.height = 800 }, 1, -640, 200, 1920, 800);
	check((struct darling_screencast_stream) { .node_id = 1, .width = 1920, .height = 800 }, 0, 0, 0, 1920, 800);
	check((struct darling_screencast_stream) { .node_id = 1, .has_position = 1, .x = 5 }, 1, 5, 0, 0, 0);
	check((struct darling_screencast_stream) { .node_id = 1 }, 0, 0, 0, 0, 0);
	if (failures == 0)
		puts("PASS: the place of a captured picture");
	return failures != 0;
}
"""

with tempfile.TemporaryDirectory(prefix="screen-capture-place-") as tmp:
    source = os.path.join(tmp, "probe.c")
    with open(source, "w") as f:
        f.write(PROBE)
    flags = subprocess.run(["pkg-config", "--cflags", "libpipewire-0.3", "dbus-1"], capture_output=True, text=True)
    if flags.returncode != 0:
        print("SKIP: PipeWire and D-Bus development files are not installed")
        sys.exit(0)
    build = subprocess.run([
        "cc", "-std=gnu11", "-Wall", "-D_GNU_SOURCE", "-Wno-misleading-indentation",
        f"-I{os.path.join(root, 'src/libpipewire/include')}",
        f"-I{os.path.join(root, 'src/libdarlingdbus/include')}",
        *flags.stdout.split(), source, os.path.join(root, "src/libpipewire/screen_capture_backend.c"),
        "-lpthread", "-o", os.path.join(tmp, "probe"),
    ], capture_output=True, text=True)
    if build.returncode != 0:
        print(build.stdout + build.stderr)
        sys.exit("FAIL: the screen capture place probe does not build")
    run = subprocess.run([os.path.join(tmp, "probe")], capture_output=True, text=True, timeout=60)
    sys.stdout.write(run.stdout + run.stderr)
    if run.returncode != 0:
        sys.exit(f"FAIL: the place of a captured picture (exit {run.returncode})")
