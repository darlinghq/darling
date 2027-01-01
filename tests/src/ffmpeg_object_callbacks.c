/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// Callbacks that a program sets in fields of FFmpeg's objects, through Darling's FFmpeg wrappers (/usr/lib/native).
// On an ARM64 guest FFmpeg is x86-64 code and cannot call the guest's functions by their addresses: mldr's
// host-library bridge has to give it others, while the program still finds its own function in the field.
// Exits 0 if everything passed, 77 if the host has no FFmpeg, 1 on failure.

#include <stdio.h>
#include <string.h>

#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>

int darling_avcodec_available(void);
int darling_avformat_available(void);
int darling_avutil_available(void);

static int failures;
#define CHECK(cond, ...) do { if (!(cond)) { printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); failures++; } } while (0)

static int marker;
static int buffersRequested;
static void *bufferOpaque;

static int get_buffer(AVCodecContext *context, AVFrame *frame, int flags)
{
	buffersRequested++;
	bufferOpaque = context->opaque;
	return avcodec_default_get_buffer2(context, frame, flags);
}

// Two packets of PCM: each call must reach get_buffer, and the field must hold it before and after.
static void test_codec_context(void)
{
	const AVCodec *codec = avcodec_find_decoder(AV_CODEC_ID_PCM_S16LE);
	AVCodecContext *context = codec ? avcodec_alloc_context3(codec) : NULL;
	AVFrame *frame = av_frame_alloc();
	AVPacket *packet = av_packet_alloc();
	CHECK(context && frame && packet, "cannot allocate the decoder");
	if (!context || !frame || !packet)
		return;
	context->sample_rate = 48000;
	context->ch_layout.order = AV_CHANNEL_ORDER_UNSPEC;
	context->ch_layout.nb_channels = 2;
	context->opaque = &marker;
	context->get_buffer2 = get_buffer;
	CHECK(avcodec_open2(context, codec, NULL) == 0, "avcodec_open2");
	CHECK(context->get_buffer2 == get_buffer, "get_buffer2 changed in avcodec_open2");
	for (int i = 1; i <= 2; i++) {
		CHECK(av_new_packet(packet, 16) == 0, "av_new_packet");
		for (int k = 0; k < 16; k++)
			packet->data[k] = (uint8_t)(i * 16 + k);
		CHECK(avcodec_send_packet(context, packet) == 0, "packet %d not taken", i);
		CHECK(avcodec_receive_frame(context, frame) == 0, "no frame %d", i);
		CHECK(buffersRequested == i, "%d buffers requested after packet %d", buffersRequested, i);
		CHECK(bufferOpaque == &marker, "the callback saw another context");
		CHECK(frame->nb_samples == 4 && frame->data[0] && !memcmp(frame->data[0], packet->data, 16), "samples of frame %d", i);
		CHECK(context->get_buffer2 == get_buffer, "get_buffer2 changed by packet %d", i);
		av_packet_unref(packet);
		av_frame_unref(frame);
	}
	av_packet_free(&packet);
	av_frame_free(&frame);
	avcodec_free_context(&context);
	CHECK(!context, "avcodec_free_context left the context");
}

static int opened;
static char openedURL[64];

static int refuse_open(AVFormatContext *context, AVIOContext **io, const char *url, int flags, AVDictionary **options)
{
	(void)io; (void)flags; (void)options;
	opened++;
	bufferOpaque = context->opaque;
	snprintf(openedURL, sizeof(openedURL), "%s", url);
	return AVERROR(EACCES);
}

// The context is passed by the address of a pointer, and freed by the failing call.
static void test_format_context(void)
{
	AVFormatContext *context = avformat_alloc_context();
	CHECK(context != NULL, "avformat_alloc_context");
	if (!context)
		return;
	context->opaque = &failures;
	context->io_open = refuse_open;
	const int result = avformat_open_input(&context, "example.mp4", NULL, NULL);
	CHECK(result == AVERROR(EACCES), "avformat_open_input: %d", result);
	CHECK(opened == 1, "io_open called %d times", opened);
	CHECK(!strcmp(openedURL, "example.mp4"), "io_open got \"%s\"", openedURL);
	CHECK(bufferOpaque == &failures, "io_open saw another context");
	CHECK(!context, "the failing avformat_open_input left the context");

	context = avformat_alloc_context();
	if (context) {
		context->io_open = refuse_open;
		avformat_free_context(context);
	}
	CHECK(opened == 1, "io_open called by avformat_free_context");
}

int main(void)
{
	if (!darling_avutil_available() || !darling_avcodec_available() || !darling_avformat_available()) {
		printf("SKIP: no FFmpeg\n");
		return 77;
	}
	setvbuf(stdout, NULL, _IONBF, 0);
	av_log_set_level(AV_LOG_QUIET);
	test_codec_context();
	test_format_context();
	puts(failures ? "FAIL" : "PASS");
	return failures != 0;
}
