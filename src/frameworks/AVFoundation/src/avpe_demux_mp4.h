/* SPDX-License-Identifier: GPL-3.0-or-later
 * AVFoundation: built-in ISO BMFF / MOV demuxer backed by QuickTime's
 * qt_mov_probe.c, used when host FFmpeg is unavailable (e.g. macOS builds).
 */
#ifndef AVPE_DEMUX_MP4_H
#define AVPE_DEMUX_MP4_H

#include "AVPlaybackEngine.h"
#include <AudioToolbox/AudioToolbox.h>

typedef struct avpe_mp4 avpe_mp4;

__attribute__((visibility("hidden"))) int64_t avpe_rescale(int64_t v, int64_t num, int64_t den);
__attribute__((visibility("hidden"))) avpe_mp4 *avpe_mp4_open(const char *path);
__attribute__((visibility("hidden"))) void avpe_mp4_close(avpe_mp4 *m);
__attribute__((visibility("hidden"))) int64_t avpe_mp4_duration_us(const avpe_mp4 *m);
__attribute__((visibility("hidden"))) int avpe_mp4_track_count(const avpe_mp4 *m);
__attribute__((visibility("hidden"))) const AVPETrackInfo *avpe_mp4_track(const avpe_mp4 *m, int index);
__attribute__((visibility("hidden"))) int avpe_mp4_video_track(const avpe_mp4 *m);
__attribute__((visibility("hidden"))) int avpe_mp4_audio_track(const avpe_mp4 *m);
__attribute__((visibility("hidden"))) bool avpe_mp4_read_packet(avpe_mp4 *m, AVPEPacket *out);
__attribute__((visibility("hidden"))) bool avpe_mp4_seek(avpe_mp4 *m, int trackIndex, int64_t timeUs);
__attribute__((visibility("hidden"))) CFTypeRef avpe_mp4_copy_format_desc(const avpe_mp4 *m, int trackIndex);
__attribute__((visibility("hidden"))) bool avpe_mp4_audio_asbd(const avpe_mp4 *m, int trackIndex,
                                                               AudioStreamBasicDescription *asbd,
                                                               CFDataRef *cookie);

#endif
