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

#ifndef COREAUDIO_FFMPEG_AVAILABILITY_H
#define COREAUDIO_FFMPEG_AVAILABILITY_H

#if defined(DARLING_NO_FFMPEG) && DARLING_NO_FFMPEG

static inline bool ffmpegCodecsAvailable()
{
	return false;
}

static inline bool ffmpegContainersAvailable()
{
	return false;
}

#else

extern "C" {
#include <libavutil/log.h>
}
#include <cstddef>
#include <mutex>

// The FFmpeg libraries are optional host libraries: when one is missing, only the
// codec and container operations that need it fail, while everything else keeps
// working. Code that calls into FFmpeg must check these first.

extern "C" {
int darling_avformat_available(void);
int darling_avcodec_available(void);
int darling_avutil_available(void);
int darling_swresample_available(void);
int darling_avformat_available_for(const char* const* names, size_t count);
int darling_avcodec_available_for(const char* const* names, size_t count);
int darling_avutil_available_for(const char* const* names, size_t count);
int darling_swresample_available_for(const char* const* names, size_t count);
}

// On arm64, darling_<library>_available() is false as soon as the host's library lacks one function of the library
// that Darling was built with, even one that nothing here calls. FFmpeg adds functions without a new library
// version, so these ask again for the functions that are called, and for av_log_set_callback: every FFmpeg has it, but
// it is not available to ARM64 code on an x86_64 host, where the structures that this code writes to are not either.
// tests/ffmpeg-functions.py compares the lists with the calls.

// FFmpeg writes its diagnostics for damaged or unrecognized media to stderr ("moov atom not found" and the like),
// but a library reports such things in its results only. Every use of FFmpeg starts with one of the checks below,
// which silences that output once, as AVFoundation does for its own FFmpeg use. The level is process-wide in
// FFmpeg, so this also covers the codec and container code of the other frameworks.
inline void ffmpegSilenceLog()
{
	static std::once_flag once;

	std::call_once(once, [] { av_log_set_level(AV_LOG_QUIET); });
}

// Decoding, encoding and sample format conversion
static inline bool ffmpegCodecsAvailable()
{
	static const char* const codec[] = {
		"av_init_packet", "av_packet_unref", "avcodec_alloc_context3", "avcodec_fill_audio_frame",
		"avcodec_find_decoder", "avcodec_find_encoder", "avcodec_flush_buffers", "avcodec_free_context",
		"avcodec_open2", "avcodec_receive_frame", "avcodec_receive_packet", "avcodec_send_frame",
		"avcodec_send_packet",
	};
	static const char* const util[] = {
		"av_channel_layout_copy", "av_channel_layout_default", "av_frame_alloc", "av_frame_free", "av_frame_unref",
		"av_free", "av_freep", "av_get_bytes_per_sample", "av_log_set_callback", "av_log_set_level", "av_malloc",
		"av_mallocz", "av_opt_set_chlayout", "av_opt_set_int", "av_samples_alloc", "av_samples_get_buffer_size", "av_strerror",
	};
	static const char* const resample[] = {
		"swr_alloc", "swr_convert", "swr_free", "swr_get_out_samples", "swr_init",
	};

	if (!(darling_avcodec_available() || darling_avcodec_available_for(codec, sizeof(codec) / sizeof(*codec))) ||
		!(darling_avutil_available() || darling_avutil_available_for(util, sizeof(util) / sizeof(*util))) ||
		!(darling_swresample_available() || darling_swresample_available_for(resample, sizeof(resample) / sizeof(*resample))))
		return false;

	ffmpegSilenceLog();
	return true;
}

// Demuxing and muxing audio files
static inline bool ffmpegContainersAvailable()
{
	static const char* const format[] = {
		"av_find_best_stream", "av_find_input_format", "av_guess_format", "av_probe_input_format", "av_read_frame",
		"av_write_frame", "av_write_trailer", "avformat_alloc_context", "avformat_alloc_output_context2",
		"avformat_close_input", "avformat_find_stream_info", "avformat_free_context", "avformat_new_stream",
		"avformat_open_input", "avformat_query_codec", "avformat_write_header", "avio_alloc_context",
		"avio_context_free", "avio_flush", "avio_seek",
	};
	static const char* const codec[] = {
		"av_packet_alloc", "av_packet_free", "av_packet_get_side_data", "av_packet_unref",
	};
	static const char* const util[] = {
		"av_channel_layout_default", "av_free", "av_freep", "av_log_set_callback", "av_log_set_level", "av_malloc",
		"av_mallocz", "av_rescale_q",
	};

	if (!(darling_avformat_available() || darling_avformat_available_for(format, sizeof(format) / sizeof(*format))) ||
		!(darling_avcodec_available() || darling_avcodec_available_for(codec, sizeof(codec) / sizeof(*codec))) ||
		!(darling_avutil_available() || darling_avutil_available_for(util, sizeof(util) / sizeof(*util))))
		return false;

	ffmpegSilenceLog();
	return true;
}

#endif

#endif
