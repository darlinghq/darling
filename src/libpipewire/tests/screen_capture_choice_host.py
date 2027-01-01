#!/usr/bin/env python3
# Host test: which of the streams that the user shared is used for a display. The portal's session and the PipeWire client
# are stand-ins in the probe, so no bus and no daemon is needed.
# usage: python3 src/libpipewire/tests/screen_capture_choice_host.py [REPO_ROOT]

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
#include <stdlib.h>
#include <unistd.h>

/* The stand-ins. */
static struct darling_screencast_stream shared[4];
static uint32_t shared_count, opened;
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
	*count = shared_count;
	return shared;
}

int darling_pw_stream_create(const struct darling_pw_stream_config *config, int fd,
	const struct darling_pw_stream_events *events, void *user_data, struct darling_pw_stream **out)
{
	close(fd);
	opened = config->target_id;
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

/* The arguments are the display (x y width height), whether it is the only one, and x,y,width,height or width,height for
 * each stream. Prints the number of the stream that is used, 0 for none. */
int main(int argc, char **argv)
{
	const struct darling_screen_capture_callbacks callbacks = { 0 };
	struct darling_screen_capture_stream *stream = NULL;

	for (int i = 6; i < argc; i++)
	{
		struct darling_screencast_stream *told = &shared[shared_count++];

		told->node_id = shared_count;
		told->has_position = sscanf(argv[i], "%d,%d,%d,%d", &told->x, &told->y, &told->width, &told->height) == 4;
		if (!told->has_position)
		{
			told->x = told->y = 0;
			sscanf(argv[i], "%d,%d", &told->width, &told->height);
		}
	}
	if (darling_screen_capture_open_display(atoi(argv[1]), atoi(argv[2]), atoi(argv[3]), atoi(argv[4]), atoi(argv[5]),
		0, 0, &callbacks, NULL, &stream) == 0)
		darling_screen_capture_close(stream);
	printf("%u\n", opened);
	return 0;
}
"""

# The display, whether it is the only one, the streams, and the number of the one that is used.
MAIN, TURNED = (0, 420, 1920, 1080), (1920, 0, 1080, 1920)
CASES = [
    # No stream has a position: the one with the size of the display.
    (MAIN, 0, ["1920,1080", "1080,1920"], 1),
    (TURNED, 0, ["1920,1080", "1080,1920"], 2),
    (MAIN, 0, ["1080,1920", "1920,1080"], 2),
    (TURNED, 0, ["1080,1920", "1920,1080"], 1),
    ((2560, 0, 1280, 800), 0, ["2560,1440", "1279,801"], 2),
    ((0, 0, 1280, 800), 1, ["2560,1440", "1280,800"], 2),
    # Its size is told as before it was turned.
    (TURNED, 0, ["2560,1440", "1920,1080"], 2),
    # None has the size, or several have it: the one that covers most of the display at 0, 0, else the first one.
    ((0, 0, 1280, 800), 0, ["1000,700", "2560,1440"], 2),
    ((0, 0, 1280, 800), 0, ["640,400", "1282,800"], 2),
    ((3000, 0, 1280, 800), 0, ["640,400", "2560,1440"], 1),
    ((0, 0, 1280, 800), 0, ["2560,1440", "1280,800", "1280,800"], 1),
    ((1280, 0, 1280, 800), 0, ["1280,800", "1280,800"], 1),
    ((0, 0, 1080, 1920), 0, ["2560,1440", "1920,1080", "1920,1080"], 1),
    # One stream.
    (TURNED, 0, ["1920,1080"], 1),
    # Any stream has a position: only that counts.
    (TURNED, 0, ["0,420,1920,1080", "1920,0,1080,1920"], 2),
    (TURNED, 0, ["0,420,1920,1080", "1080,1920"], 0),
    (MAIN, 0, ["0,420,1920,1080", "1920,1080"], 1),
]

with tempfile.TemporaryDirectory(prefix="screen-capture-choice-") as tmp:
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
        sys.exit("FAIL: the screen capture choice probe does not build")
    failed = 0
    for display, only, streams, expected in CASES:
        run = subprocess.run([os.path.join(tmp, "probe"), *map(str, display), str(only), *streams], capture_output=True,
                             text=True, timeout=60)
        if run.returncode != 0 or run.stdout.strip() != str(expected):
            print(f"FAIL: display {display} of {streams}: stream {run.stdout.strip()}, expected {expected} {run.stderr}")
            failed += 1
if failed:
    sys.exit(f"FAIL: {failed} of {len(CASES)} choices of a stream")
print("PASS: the stream that is used for a display")
