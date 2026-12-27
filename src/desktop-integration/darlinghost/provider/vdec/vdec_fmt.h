/* SPDX-License-Identifier: GPL-3.0-only */
/* Format description, output attributes and decompression session for the vdec provider. Host code, public Apple API only. */
#ifndef VDEC_FMT_H
#define VDEC_FMT_H

#include <CoreMedia/CoreMedia.h>
#include <CoreVideo/CoreVideo.h>
#include <VideoToolbox/VideoToolbox.h>

/* One access unit as the feed side holds it: the bytes are copied, not referenced, by vdec_fmt_make_sample. */
typedef struct {
	CMTime pts, dts;
	int keyframe;
	const uint8_t *data;
	size_t len;
	int discontinuity; /* ResetDecoderBeforeDecoding on the sample */
} vdec_sample;

typedef enum { VDEC_OUT_420V, VDEC_OUT_420F, VDEC_OUT_BGRA } vdec_out_fmt;

/* paramErr for a malformed avcC; otherwise the CoreMedia status. *out is +1 on success. */
OSStatus vdec_fmt_create_desc(const uint8_t *avcc, size_t n, CMVideoFormatDescriptionRef *out);
OSType vdec_fmt_pixel_type(vdec_out_fmt f);
/* +1, or NULL for an unknown format. No size and no IOSurface keys: VT crops to the clean aperture and owns the allocation. */
CFDictionaryRef vdec_fmt_attrs(vdec_out_fmt f);
/* low_latency leaves VT's real-time default; otherwise real-time is switched off and a refusal is an error. */
OSStatus vdec_fmt_session_create(CMVideoFormatDescriptionRef desc, vdec_out_fmt f, int low_latency,
    VTDecompressionOutputCallback cb, void *refcon, VTDecompressionSessionRef *out);
/* +1 sample buffer with its own copy of s->data, NotSync set unless keyframe,
 * the reset attachment set for a discontinuity. Nothing is leaked on failure. */
OSStatus vdec_fmt_make_sample(const vdec_sample *s, CMFormatDescriptionRef fd, CMSampleBufferRef *out);
/* primaries, transfer, matrix as ITU-T H.273 codes; 2 (unspecified) for anything unknown. */
void vdec_fmt_cicp(CVPixelBufferRef pb, uint8_t cicp[3]);

#endif
