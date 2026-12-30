#!/usr/bin/env python3
# Host test: a buffer that a video source marks as having no picture is given back, and the next one is taken. The client
# is compiled into the probe with a queue of buffers in place of PipeWire's. No daemon is needed.
# usage: python3 src/libpipewire/tests/video_buffer_marks_host.py [REPO_ROOT]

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
#include <pipewire/pipewire.h>
#include <stdio.h>

static struct pw_buffer *waiting[4], *given_back[4];
static int next, returned;

static struct pw_buffer *take(struct pw_stream *stream) { return next < 4 ? waiting[next++] : NULL; }
static int give(struct pw_stream *stream, struct pw_buffer *buffer) { given_back[returned++] = buffer; return 0; }

#define pw_stream_dequeue_buffer take
#define pw_stream_queue_buffer give
#include "pipe_client.c"

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); failures++; } } while (0)

struct sample
{
	struct pw_buffer buffer;
	struct spa_buffer spa;
	struct spa_data data;
	struct spa_chunk chunk;
	struct spa_meta meta;
	struct spa_meta_header header;
	unsigned char pixels[16];
};

static void prepare(struct sample *s, unsigned int size, int chunk_flags, unsigned int header_flags)
{
	memset(s, 0, sizeof(*s));
	s->chunk = (struct spa_chunk) { .size = size, .stride = 8, .flags = chunk_flags };
	s->data = (struct spa_data) { .type = SPA_DATA_MemPtr, .maxsize = sizeof(s->pixels), .data = s->pixels, .chunk = &s->chunk };
	s->header.flags = header_flags;
	s->meta = (struct spa_meta) { .type = SPA_META_Header, .size = sizeof(s->header), .data = &s->header };
	s->spa = (struct spa_buffer) { .n_metas = 1, .n_datas = 1, .metas = &s->meta, .datas = &s->data };
	s->buffer.buffer = &s->spa;
}

int main(void)
{
	struct darling_pw_stream stream = { .config = { .media = DARLING_PW_MEDIA_VIDEO, .capture = 1 } };
	struct darling_pw_buffer out;
	struct sample samples[4];
	void *cookie = NULL;

	prepare(&samples[0], 16, SPA_CHUNK_FLAG_CORRUPTED, 0);
	prepare(&samples[1], 0, SPA_CHUNK_FLAG_NONE, 0);
	prepare(&samples[2], 16, SPA_CHUNK_FLAG_NONE, SPA_META_HEADER_FLAG_CORRUPTED);
	prepare(&samples[3], 16, SPA_CHUNK_FLAG_NONE, 0);
	for (int i = 0; i < 4; i++)
		waiting[i] = &samples[i].buffer;
	CHECK(darling_pw_stream_dequeue(&stream, &out, &cookie) == 1);
	CHECK(cookie == &samples[3].buffer && out.data == samples[3].pixels && out.filled == 16);
	CHECK(returned == 3 && given_back[0] == waiting[0] && given_back[1] == waiting[1] && given_back[2] == waiting[2]);
	CHECK(darling_pw_stream_dequeue(&stream, &out, &cookie) == 0);

	/* An empty buffer of a sound source is delivered as before. */
	stream.config.media = DARLING_PW_MEDIA_AUDIO;
	next = 1;
	CHECK(darling_pw_stream_dequeue(&stream, &out, &cookie) == 1 && cookie == &samples[1].buffer && out.filled == 0);

	if (failures == 0)
		puts("PASS: buffers without a picture are skipped");
	return failures != 0;
}
"""

with tempfile.TemporaryDirectory(prefix="video-buffer-marks-") as tmp:
    source = os.path.join(tmp, "probe.c")
    with open(source, "w") as f:
        f.write(PROBE)
    flags = subprocess.run(["pkg-config", "--cflags", "--libs", "libpipewire-0.3"], capture_output=True, text=True)
    if flags.returncode != 0:
        print("SKIP: PipeWire development files are not installed")
        sys.exit(0)
    build = subprocess.run([
        "cc", "-std=gnu11", "-Wall", "-D_GNU_SOURCE",
        f"-I{os.path.join(root, 'src/libpipewire/include')}",
        f"-I{os.path.join(root, 'src/libpipewire')}",
        source, os.path.join(root, "src/libpipewire/pipe_audio_info.c"),
        *flags.stdout.split(), "-lpthread", "-lm", "-o", os.path.join(tmp, "probe"),
    ], capture_output=True, text=True)
    if build.returncode != 0:
        print(build.stdout + build.stderr)
        sys.exit("FAIL: the video buffer probe does not build")
    run = subprocess.run([os.path.join(tmp, "probe")], capture_output=True, text=True, timeout=60)
    sys.stdout.write(run.stdout + run.stderr)
    if run.returncode != 0:
        sys.exit(f"FAIL: video buffer marks (exit {run.returncode})")
