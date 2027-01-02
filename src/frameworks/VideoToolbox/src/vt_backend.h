/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef _VT_BACKEND_H_
#define _VT_BACKEND_H_

#include <CoreMedia/CoreMedia.h>
#include <CoreVideo/CoreVideo.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct vt_dh_session vt_dh_session;

typedef OSStatus (*vt_dh_alloc_buf_fn)(void *ctx, size_t w, size_t h, OSType fmt, CVPixelBufferRef *out);
typedef void (*vt_dh_deliver_fn)(void *ctx, int64_t opaqueId, OSStatus status, bool dropped, CVPixelBufferRef pixbuf);

bool vt_dh_codec_supported(CMVideoCodecType codecType);
bool vt_dh_is_terminal(const vt_dh_session *s);
OSStatus vt_dh_open(CMVideoFormatDescriptionRef formatDesc, OSType outputFormat, bool realTime, vt_dh_session **out);
void vt_dh_close(vt_dh_session *s);
OSStatus vt_dh_submit(vt_dh_session *s, const uint8_t *data, size_t len, CMTime pts, CMTime dts, CMTime dur,
	bool keyframe, int64_t opaqueId, OSType outputFormat, CMVideoFormatDescriptionRef formatDesc,
	vt_dh_alloc_buf_fn allocBuf, vt_dh_deliver_fn deliver, void *ctx);
OSStatus vt_dh_poll_frames(vt_dh_session *s, OSType outputFormat, CMVideoFormatDescriptionRef formatDesc,
	vt_dh_alloc_buf_fn allocBuf, vt_dh_deliver_fn deliver, void *ctx, uint32_t firstTimeoutUs);
OSStatus vt_dh_drain(vt_dh_session *s, OSType outputFormat, CMVideoFormatDescriptionRef formatDesc,
	vt_dh_alloc_buf_fn allocBuf, vt_dh_deliver_fn deliver, void *ctx);

#endif
