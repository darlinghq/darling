/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

// A 32-bit program (i386 or PowerPC) that uses the host's libpulse through Darling's wrapper (libpulse.dylib,
// src/native), as CoreAudio's PulseAudio backend does: in process through the bridge (src/startup/mldr/emu/emu_hostlib32.c
// and the buffer thunks of emu_hostlib32_pulse.c). It runs the library's own main loop (pa_mainloop) and covers: a
// context that connects (its state callback runs in the guest), the sink list (a callback that is given structs with
// strings, arrays and a channel map), a playback stream whose samples are native-endian floats (big-endian on ppc), the
// buffer that pa_stream_begin_write lends and pa_stream_write takes back, the write callback, and the stream's timing.
// It plays 1 second of a 440 Hz tone with a rising level (0.1 to 0.9), the tone that audio-ramp.py of darling-skills
// analyses.
//
//   clang -target i386-apple-macos10.13 -isysroot $SDK -I/usr/include -o i386_pulse tests/mldr/i386_pulse.c \
//     $DESTDIR/usr/libexec/darling/usr/lib/native/libpulse.dylib
//
// Run it in Darling with a PulseAudio or PipeWire server. tests/ppc-hostlibs/build.sh builds it for ppc.

#include <math.h>
#include <pulse/pulseaudio.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// The samples are the guest's native floats. PA_SAMPLE_FLOAT32NE is not used: the library's header decides the byte order
// by the __BYTE_ORDER of the host's C library headers, which a guest does not compile with.
#ifdef __BIG_ENDIAN__
#define SAMPLE_FORMAT PA_SAMPLE_FLOAT32BE
#else
#define SAMPLE_FORMAT PA_SAMPLE_FLOAT32LE
#endif

static int g_failed;

static void expect(int ok, const char* what)
{
	printf("%s: %s\n", ok ? "ok" : "FAIL", what);
	if (!ok)
		g_failed = 1;
}

static int g_contextState;
static int g_sinks;
static int g_sinkListDone;
static char g_firstSink[256];
static int g_firstSinkChannels;
static int g_firstSinkPorts;
static size_t g_writeRequests;

static void contextState(pa_context* c, void* userdata)
{
	g_contextState = pa_context_get_state(c);
}

static void sinkInfo(pa_context* c, const pa_sink_info* info, int eol, void* userdata)
{
	if (eol) {
		g_sinkListDone = 1;
		return;
	}
	if (g_sinks++ == 0) {
		strncpy(g_firstSink, info->name ? info->name : "", sizeof(g_firstSink) - 1);
		g_firstSinkChannels = info->channel_map.channels;
		g_firstSinkPorts = (int)info->n_ports;
		printf("sink %s (%s), %u channels, %u Hz\n", info->name, info->description ? info->description : "",
			(unsigned)info->sample_spec.channels, (unsigned)info->sample_spec.rate);
	}
}

static void writeCallback(pa_stream* s, size_t length, void* userdata)
{
	g_writeRequests++;
}

// Runs the main loop until done() (without ever blocking: a server that does not answer fails the test)
static int iterate(pa_mainloop* loop, int (*done)(void))
{
	for (int i = 0; i < 2000 && !done(); i++) {
		int retval;
		if (pa_mainloop_iterate(loop, 0, &retval) < 0)
			return -1;
		usleep(5000);
	}
	return done() ? 0 : -1;
}

static int contextReady(void) { return g_contextState == PA_CONTEXT_READY || g_contextState == PA_CONTEXT_FAILED; }
static int sinkListDone(void) { return g_sinkListDone; }
static pa_stream* g_stream;
static int streamReady(void)
{
	const pa_stream_state_t state = pa_stream_get_state(g_stream);
	return state == PA_STREAM_READY || state == PA_STREAM_FAILED;
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	pa_mainloop* loop = pa_mainloop_new();
	expect(loop != NULL, "pa_mainloop_new");
	pa_context* context = pa_context_new(pa_mainloop_get_api(loop), "darling-pulse-test");
	expect(context != NULL, "pa_context_new");
	pa_context_set_state_callback(context, contextState, NULL);
	expect(pa_context_connect(context, NULL, PA_CONTEXT_NOFLAGS, NULL) >= 0, "pa_context_connect");
	iterate(loop, contextReady);
	expect(g_contextState == PA_CONTEXT_READY, "the context is ready (its state callback ran)");
	if (g_contextState != PA_CONTEXT_READY) {
		printf("FAIL\n");
		return 1;
	}

	pa_operation* op = pa_context_get_sink_info_list(context, sinkInfo, NULL);
	expect(op != NULL, "pa_context_get_sink_info_list");
	iterate(loop, sinkListDone);
	pa_operation_unref(op);
	expect(g_sinks >= 1 && g_firstSink[0] != 0, "the sink list has a sink with a name");
	expect(g_firstSinkChannels >= 1 && g_firstSinkChannels <= PA_CHANNELS_MAX, "its channel map");
	expect(g_firstSinkPorts >= 0, "its ports");

	pa_sample_spec spec;
	spec.format = SAMPLE_FORMAT;
	spec.rate = 22050;
	spec.channels = 2;
	g_stream = pa_stream_new(context, "darling-pulse-test", &spec, NULL);
	expect(g_stream != NULL, "pa_stream_new");
	pa_stream_set_write_callback(g_stream, writeCallback, NULL);
	pa_buffer_attr attr;
	attr.maxlength = (uint32_t)-1;
	attr.tlength = 22050 * 8 / 5;
	attr.prebuf = 0; // start playing at once: a server that waits to be given a whole buffer first would stall the loop below
	attr.minreq = (uint32_t)-1;
	attr.fragsize = (uint32_t)-1;
	expect(pa_stream_connect_playback(g_stream, NULL, &attr, PA_STREAM_ADJUST_LATENCY, NULL, NULL) == 0,
		"pa_stream_connect_playback");
	iterate(loop, streamReady);
	expect(pa_stream_get_state(g_stream) == PA_STREAM_READY, "the stream is ready");
	const pa_sample_spec* granted = pa_stream_get_sample_spec(g_stream);
	expect(granted != NULL && granted->rate == 22050 && granted->channels == 2 && granted->format == SAMPLE_FORMAT,
		"the stream's sample spec");

	// 1 second of tone, written in blocks through the library's buffers
	const unsigned total = 22050;
	unsigned frame = 0;
	int borrowed = 0, wrote = 0;
	for (int round = 0; round < 4000 && frame < total; round++) {
		const size_t writable = pa_stream_writable_size(g_stream);
		if (writable != (size_t)-1 && writable >= 2205 * 8) {
			void* data = NULL;
			size_t bytes = 2205 * 8;
			const int r = pa_stream_begin_write(g_stream, &data, &bytes);
			if (r < 0 || data == NULL || bytes < 2205 * 8) {
				printf("pa_stream_begin_write returned %d, data %p, %u bytes\n", r, data, (unsigned)bytes);
				expect(0, "pa_stream_begin_write gives a buffer");
				break;
			}
			borrowed++;
			float* out = (float*)data;
			for (unsigned i = 0; i < 2205; i++) {
				const unsigned n = frame + i;
				const double level = 0.1 + 0.8 * (double)n / (double)total;
				out[2 * i] = out[2 * i + 1] = (float)(level * sin(2 * M_PI * 440.0 * (double)n / 22050.0));
			}
			if (pa_stream_write(g_stream, data, 2205 * 8, NULL, 0, PA_SEEK_RELATIVE) < 0) {
				expect(0, "pa_stream_write");
				break;
			}
			wrote++;
			frame += 2205;
		}
		int retval;
		pa_mainloop_iterate(loop, 0, &retval);
		usleep(5000);
	}
	expect(frame >= total, "the whole tone was written");
	expect(borrowed == wrote && wrote >= 10, "the buffers were lent and written back");
	expect(g_writeRequests > 0, "the write callback ran");

	pa_usec_t latency = 0;
	int negative = 0;
	for (int i = 0; i < 200 && pa_stream_get_latency(g_stream, &latency, &negative) < 0; i++) {
		int retval;
		pa_mainloop_iterate(loop, 0, &retval);
		usleep(5000);
	}
	printf("latency %llu us\n", (unsigned long long)latency);

	pa_operation* drain = pa_stream_drain(g_stream, NULL, NULL);
	expect(drain != NULL, "pa_stream_drain");
	for (int i = 0; i < 2000 && drain && pa_operation_get_state(drain) == PA_OPERATION_RUNNING; i++) {
		int retval;
		pa_mainloop_iterate(loop, 0, &retval);
		usleep(5000);
	}
	if (drain)
		pa_operation_unref(drain);
	pa_stream_disconnect(g_stream);
	pa_stream_unref(g_stream);
	pa_context_disconnect(context);
	pa_context_unref(context);
	pa_mainloop_free(loop);
	printf("%s\n", g_failed ? "FAIL" : "PASS");
	return g_failed;
}
