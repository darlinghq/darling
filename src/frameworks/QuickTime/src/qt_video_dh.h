/* SPDX-License-Identifier: GPL-3.0-or-later
 * QuickTime: H.264 ('avc1'/'h264') video track decode via libdarlinghost.
 */
#ifndef QT_VIDEO_DH_H
#define QT_VIDEO_DH_H

#include <stddef.h>
#include <stdint.h>

#include "qt_mov_probe.h"

struct qt_video_dh;

__attribute__((visibility("hidden")))
struct qt_video_dh *qt_video_dh_new(const struct qt_mov_samples *samples,
                                    const uint8_t *data, size_t data_length,
                                    int width, int height);
__attribute__((visibility("hidden")))
void qt_video_dh_free(struct qt_video_dh *dh);
__attribute__((visibility("hidden")))
size_t qt_video_dh_sample_at(const struct qt_video_dh *dh, uint64_t time);
__attribute__((visibility("hidden")))
const uint8_t *qt_video_dh_frame(struct qt_video_dh *dh, size_t disp_index);

#endif
