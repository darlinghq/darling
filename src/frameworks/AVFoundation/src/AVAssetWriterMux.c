/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

#include "AVAssetWriterMux.h"

#include <libavformat/avformat.h>
#include <libavutil/avutil.h>
#include <libavutil/mem.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// The FFmpeg libraries are optional host libraries (see CoreAudio/FFmpegAvailability.h): check before calling
// into them.
extern int darling_avformat_available(void);
extern int darling_avcodec_available(void);
extern int darling_avutil_available(void);
extern int darling_avformat_available_for(const char *const *names, size_t count);
extern int darling_avcodec_available_for(const char *const *names, size_t count);
extern int darling_avutil_available_for(const char *const *names, size_t count);

#define IO_BUFFER_SIZE 65536
#define MAX_STREAMS 8

struct AVAWMux {
	AVFormatContext *format;
	AVIOContext *io;
	int fd;
	bool started;
	AVRational timeBase[MAX_STREAMS]; // the time base of the timestamps the client passes, per stream
};

// Writes through the guest file descriptor, so any path the guest can create is writable without translating
// it for the host.
#if LIBAVFORMAT_VERSION_MAJOR >= 61
static int mux_write(void *opaque, const uint8_t *buffer, int size)
#else
static int mux_write(void *opaque, uint8_t *buffer, int size)
#endif
{
	AVAWMux *mux = opaque;
	int done = 0;
	while (done < size) {
		ssize_t n = write(mux->fd, buffer + done, (size_t)(size - done));
		if (n < 0) {
			if (errno == EINTR)
				continue;
			return AVERROR(errno);
		}
		done += (int)n;
	}
	return size;
}

static int64_t mux_seek(void *opaque, int64_t offset, int whence)
{
	AVAWMux *mux = opaque;
	whence &= ~AVSEEK_FORCE;
	if (whence == AVSEEK_SIZE)
		return AVERROR(ENOSYS);
	if (whence != SEEK_SET && whence != SEEK_CUR && whence != SEEK_END)
		return AVERROR(EINVAL);
	off_t pos = lseek(mux->fd, (off_t)offset, whence);
	return pos < 0 ? AVERROR(errno) : (int64_t)pos;
}

static void set_error(char *out, size_t size, const char *message)
{
	if (out != NULL && size > 0)
		snprintf(out, size, "%s", message);
}

static void mux_free(AVAWMux *mux)
{
	if (mux->format != NULL) {
		mux->format->pb = NULL;
		avformat_free_context(mux->format);
	}
	if (mux->io != NULL) {
		av_freep(&mux->io->buffer);
		avio_context_free(&mux->io);
	}
	if (mux->fd >= 0)
		close(mux->fd);
	free(mux);
}

// The host's FFmpeg can lack functions that Darling was built with and nobody calls: then ask for the called ones
// (see CoreAudio/FFmpegAvailability.h, also for av_log_set_callback).
// tests/ffmpeg-functions.py compares the lists with the calls.
static int ffmpeg_available(void)
{
	static const char *const format[] = {
		"av_interleaved_write_frame", "av_write_trailer", "avformat_alloc_output_context2",
		"avformat_free_context", "avformat_new_stream", "avformat_write_header", "avio_alloc_context",
		"avio_context_free", "avio_flush",
	};
	static const char *const codec[] = {
		"av_new_packet", "av_packet_alloc", "av_packet_free", "av_packet_rescale_ts",
	};
	static const char *const util[] = {
		"av_channel_layout_default", "av_free", "av_freep", "av_log_set_callback", "av_malloc", "av_mallocz",
	};

	return (darling_avformat_available() || darling_avformat_available_for(format, sizeof(format) / sizeof(*format))) &&
		(darling_avcodec_available() || darling_avcodec_available_for(codec, sizeof(codec) / sizeof(*codec))) &&
		(darling_avutil_available() || darling_avutil_available_for(util, sizeof(util) / sizeof(*util)));
}

AVAWMux *AVAWMuxCreate(const char *path, AVAWMuxFormat format, char *errorOut, size_t errorSize)
{
	if (!ffmpeg_available()) {
		set_error(errorOut, errorSize, "the host FFmpeg libraries are not available");
		return NULL;
	}
	AVAWMux *mux = calloc(1, sizeof(*mux));
	if (mux == NULL)
		return NULL;
	mux->fd = open(path, O_CREAT | O_EXCL | O_WRONLY | O_CLOEXEC, 0644);
	if (mux->fd < 0) {
		set_error(errorOut, errorSize, strerror(errno));
		free(mux);
		return NULL;
	}
	unsigned char *buffer = av_malloc(IO_BUFFER_SIZE);
	if (buffer != NULL)
		mux->io = avio_alloc_context(buffer, IO_BUFFER_SIZE, 1, mux, NULL, mux_write, mux_seek);
	if (mux->io == NULL) {
		av_free(buffer);
		set_error(errorOut, errorSize, "out of memory");
		mux_free(mux);
		unlink(path);
		return NULL;
	}
	if (avformat_alloc_output_context2(&mux->format, NULL, format == AVAWMuxMOV ? "mov" : "mp4", NULL) < 0) {
		set_error(errorOut, errorSize, "the host FFmpeg has no mov/mp4 muxer");
		mux_free(mux);
		unlink(path);
		return NULL;
	}
	mux->format->pb = mux->io;
	mux->format->flags |= AVFMT_FLAG_CUSTOM_IO;
	return mux;
}

static AVStream *new_stream(AVAWMux *mux, AVAWMuxCodec codec, const uint8_t *extradata, size_t extradataSize,
                            enum AVMediaType type)
{
	if (mux->started || mux->format->nb_streams >= MAX_STREAMS)
		return NULL;
	AVStream *stream = avformat_new_stream(mux->format, NULL);
	if (stream == NULL)
		return NULL;
	AVCodecParameters *par = stream->codecpar;
	par->codec_type = type;
	switch (codec) {
		case AVAWMuxH264: par->codec_id = AV_CODEC_ID_H264; par->codec_tag = MKTAG('a', 'v', 'c', '1'); break;
		case AVAWMuxHEVC: par->codec_id = AV_CODEC_ID_HEVC; par->codec_tag = MKTAG('h', 'v', 'c', '1'); break;
		case AVAWMuxAAC: par->codec_id = AV_CODEC_ID_AAC; break;
	}
	if (extradataSize > 0) {
		par->extradata = av_mallocz(extradataSize + AV_INPUT_BUFFER_PADDING_SIZE);
		if (par->extradata == NULL)
			return NULL;
		memcpy(par->extradata, extradata, extradataSize);
		par->extradata_size = (int)extradataSize;
	}
	return stream;
}

int AVAWMuxAddVideo(AVAWMux *mux, AVAWMuxCodec codec, int width, int height, int timeScale,
                    const uint8_t *extradata, size_t extradataSize)
{
	AVStream *stream = new_stream(mux, codec, extradata, extradataSize, AVMEDIA_TYPE_VIDEO);
	if (stream == NULL)
		return -1;
	stream->codecpar->width = width;
	stream->codecpar->height = height;
	stream->time_base = mux->timeBase[stream->index] = (AVRational){ 1, timeScale };
	return stream->index;
}

int AVAWMuxAddAudio(AVAWMux *mux, AVAWMuxCodec codec, int sampleRate, int channels,
                    const uint8_t *extradata, size_t extradataSize)
{
	AVStream *stream = new_stream(mux, codec, extradata, extradataSize, AVMEDIA_TYPE_AUDIO);
	if (stream == NULL)
		return -1;
	stream->codecpar->sample_rate = sampleRate;
	av_channel_layout_default(&stream->codecpar->ch_layout, channels);
	stream->time_base = mux->timeBase[stream->index] = (AVRational){ 1, sampleRate };
	return stream->index;
}

bool AVAWMuxStart(AVAWMux *mux)
{
	if (mux->started || avformat_write_header(mux->format, NULL) < 0)
		return false;
	mux->started = true;
	return true;
}

bool AVAWMuxWrite(AVAWMux *mux, int stream, const uint8_t *data, size_t size, int64_t pts, int64_t dts,
                  int64_t duration, bool keyFrame)
{
	if (!mux->started || stream < 0 || (unsigned)stream >= mux->format->nb_streams)
		return false;
	AVPacket *packet = av_packet_alloc();
	if (packet == NULL)
		return false;
	bool ok = av_new_packet(packet, (int)size) == 0;
	if (ok) {
		memcpy(packet->data, data, size);
		packet->stream_index = stream;
		packet->pts = pts;
		packet->dts = dts;
		packet->duration = duration;
		packet->flags = keyFrame ? AV_PKT_FLAG_KEY : 0;
		// The muxer may have changed the stream's time base when it wrote the header.
		av_packet_rescale_ts(packet, mux->timeBase[stream], mux->format->streams[stream]->time_base);
		ok = av_interleaved_write_frame(mux->format, packet) == 0;
	}
	av_packet_free(&packet);
	return ok;
}

bool AVAWMuxFinish(AVAWMux *mux)
{
	bool ok = mux->started && av_write_trailer(mux->format) >= 0;
	if (ok) {
		avio_flush(mux->io);
		ok = fsync(mux->fd) == 0 || errno == EINVAL;
	}
	mux_free(mux);
	return ok;
}

void AVAWMuxAbort(AVAWMux *mux)
{
	mux_free(mux);
}
