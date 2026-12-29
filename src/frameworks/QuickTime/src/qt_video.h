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

/* Decoding of the video tracks of a movie, and of single images: Cinepak
 * ('cvid'), 8-bit Animation ('rle ') and 8-bit Graphics ('smc '). */

#ifndef QT_VIDEO_H
#define QT_VIDEO_H

#include <stddef.h>
#include <stdint.h>

#include "qt_mov_probe.h"

struct qt_video;

/* The video of a track whose samples lie in data (the file, or the data fork,
 * their offsets are in). The samples and description are copied. NULL if the
 * codec or format is not supported, or the data cannot be used. */
__attribute__((visibility("hidden")))
struct qt_video *qt_video_new(const struct qt_mov_samples *samples,
                              const void *data, size_t data_length);
__attribute__((visibility("hidden")))
void qt_video_free(struct qt_video *video);
__attribute__((visibility("hidden")))
void qt_video_size(const struct qt_video *video, int *width, int *height);
/* The sample shown at a media time: the last that starts at or before it. */
__attribute__((visibility("hidden")))
size_t qt_video_sample_at(const struct qt_video *video, uint64_t time);
/* The picture after sample index has been decoded, as rows of width * 4
 * bytes in the order A, R, G, B. It stays valid until the next call. */
__attribute__((visibility("hidden")))
const uint8_t *qt_video_frame(struct qt_video *video, size_t index);

/* Whether images of a codec and a depth are decoded here. */
__attribute__((visibility("hidden")))
int qt_video_codec_supported(uint32_t codec, int depth);
/* One image decoded on its own into argb (width * height * 4 bytes, A R G B),
 * which holds the picture to draw over: pixels the data leaves alone keep
 * their values. palette: the colors of an indexed codec, or NULL for the
 * standard 8-bit table. 0 if the codec is not supported or memory is
 * short. */
__attribute__((visibility("hidden")))
int qt_video_decode_image(uint32_t codec, int depth, int width, int height,
                          const uint8_t palette[256][3], const void *data,
                          size_t length, uint8_t *argb);

#endif
