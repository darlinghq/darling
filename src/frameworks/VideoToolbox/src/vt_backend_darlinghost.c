/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "vt_backend.h"
#include <VideoToolbox/VTErrors.h>
#include <darlinghost.h>
#include <limits.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define VT_DH_DEADLINE_NS (10ULL * 1000000000ULL)
#define VT_DH_BARRIER_BASE 0xB000000000000000ULL

typedef struct {
	uint32_t conn;
	uint32_t refs;
} dh_conn_ref;

struct vt_dh_session {
	dh_conn_ref *cref;
	uint32_t sess;
	uint64_t next_barrier;
	bool terminal;
};

static pthread_mutex_t g_conn_mu = PTHREAD_MUTEX_INITIALIZER;
static dh_conn_ref *g_conn;

static uint64_t now_ns(void) { return clock_gettime_nsec_np(CLOCK_UPTIME_RAW); }

static int32_t conn_acquire(dh_conn_ref **out)
{
	pthread_mutex_lock(&g_conn_mu);
	if (!g_conn) {
		uint32_t c = 0, ver = 0, mode = 0;
		int32_t r = dh_connect(DH_API_VERSION, 0, &c, &ver, &mode);
		if (r == DH_E_PROVIDER)
			r = dh_connect(DH_API_VERSION, DH_OFFSCREEN, &c, &ver, &mode);
		if (r != DH_OK) {
			pthread_mutex_unlock(&g_conn_mu);
			return r;
		}
		dh_conn_ref *cr = (dh_conn_ref *)malloc(sizeof(*cr));
		if (!cr) {
			pthread_mutex_unlock(&g_conn_mu);
			(void)dh_disconnect(c);
			return DH_E_LIMIT;
		}
		cr->conn = c;
		cr->refs = 0;
		g_conn = cr;
	}
	g_conn->refs++;
	*out = g_conn;
	pthread_mutex_unlock(&g_conn_mu);
	return DH_OK;
}

static void conn_release_impl(dh_conn_ref *cr, bool force_detach)
{
	if (!cr) return;
	pthread_mutex_lock(&g_conn_mu);
	if (force_detach && g_conn == cr) g_conn = NULL;
	bool drop = (cr->refs > 0 && --cr->refs == 0);
	if (drop && g_conn == cr) g_conn = NULL;
	pthread_mutex_unlock(&g_conn_mu);
	if (drop) { (void)dh_disconnect(cr->conn); free(cr); }
}
static void conn_release(dh_conn_ref *cr) { conn_release_impl(cr, false); }
static void conn_drop_stale(dh_conn_ref *cr) { conn_release_impl(cr, true); }

bool vt_dh_codec_supported(CMVideoCodecType codecType)
{
	return codecType == kCMVideoCodecType_H264 || codecType == 0x68323634u; /* 'h264' */
}

bool vt_dh_is_terminal(const vt_dh_session *s) { return s && s->terminal; }

static bool output_fmt_ok(OSType fmt)
{
	return fmt == kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange ||
		fmt == kCVPixelFormatType_420YpCbCr8BiPlanarFullRange ||
		fmt == kCVPixelFormatType_420YpCbCr8Planar ||
		fmt == kCVPixelFormatType_32BGRA || fmt == kCVPixelFormatType_32ARGB;
}

static uint32_t dh_pixfmt_for(OSType fmt)
{
	if (fmt == kCVPixelFormatType_420YpCbCr8BiPlanarFullRange) return DH_VPIX_420F;
	if (fmt == kCVPixelFormatType_32BGRA || fmt == kCVPixelFormatType_32ARGB) return DH_VPIX_BGRA;
	return DH_VPIX_420V;
}

static OSStatus map_dh_open_err(int32_t r)
{
	if (r == DH_E_UNSUPPORTED) return kVTCouldNotFindVideoDecoderErr;
	if (r == DH_E_INVAL) return kVTVideoDecoderUnsupportedDataFormatErr;
	if (r == DH_E_LIMIT) return kVTVideoDecoderNotAvailableNowErr;
	return kVTVideoDecoderMalfunctionErr;
}

OSStatus vt_dh_open(CMVideoFormatDescriptionRef formatDesc, OSType outputFormat, bool realTime, vt_dh_session **out)
{
	if (!formatDesc || !out) return kVTParameterErr;
	*out = NULL;
	if (!vt_dh_codec_supported(CMFormatDescriptionGetMediaSubType(formatDesc))) return kVTCouldNotFindVideoDecoderErr;
	if (!output_fmt_ok(outputFormat)) return kVTPixelTransferNotSupportedErr;

	CMVideoDimensions dims = CMVideoFormatDescriptionGetDimensions(formatDesc);
	if (dims.width <= 0 || dims.height <= 0 || dims.width > 8192 || dims.height > 8192)
		return kVTVideoDecoderUnsupportedDataFormatErr;

	CFDictionaryRef atoms = (CFDictionaryRef)CMFormatDescriptionGetExtension(formatDesc,
		kCMFormatDescriptionExtension_SampleDescriptionExtensionAtoms);
	if (!atoms || CFGetTypeID(atoms) != CFDictionaryGetTypeID()) return kVTVideoDecoderUnsupportedDataFormatErr;
	CFDataRef avcc = (CFDataRef)CFDictionaryGetValue(atoms, CFSTR("avcC"));
	if (!avcc || CFGetTypeID(avcc) != CFDataGetTypeID()) return kVTVideoDecoderUnsupportedDataFormatErr;
	CFIndex avccLen = CFDataGetLength(avcc);
	if (avccLen <= 0 || (uint64_t)avccLen > UINT32_MAX) return kVTVideoDecoderUnsupportedDataFormatErr;

	dh_vdec_desc desc = { .codec = DH_VCODEC_AVC1, .w = (uint32_t)dims.width, .h = (uint32_t)dims.height,
		.out_format = dh_pixfmt_for(outputFormat), .flags = realTime ? DH_VDEC_LOW_LATENCY : 0 };
	dh_conn_ref *cref = NULL;
	uint32_t sess = 0;
	int32_t r = conn_acquire(&cref);
	if (r != DH_OK) return map_dh_open_err(r);

	r = dh_vdec_create(cref->conn, &desc, CFDataGetBytePtr(avcc), (uint32_t)avccLen, &sess);
	if (r == DH_E_HANDLE || r == DH_E_DISCONNECTED || r == DH_E_PROVIDER_GONE) {
		conn_drop_stale(cref);
		if ((r = conn_acquire(&cref)) != DH_OK) return map_dh_open_err(r);
		r = dh_vdec_create(cref->conn, &desc, CFDataGetBytePtr(avcc), (uint32_t)avccLen, &sess);
	}
	if (r != DH_OK) { conn_release(cref); return map_dh_open_err(r); }

	vt_dh_session *s = (vt_dh_session *)calloc(1, sizeof(*s));
	if (!s) { (void)dh_vdec_destroy(cref->conn, sess); conn_release(cref); return kVTAllocationFailedErr; }
	s->cref = cref;
	s->sess = sess;
	s->next_barrier = VT_DH_BARRIER_BASE;
	*out = s;
	return noErr;
}

void vt_dh_close(vt_dh_session *s)
{
	if (!s) return;
	(void)dh_vdec_destroy(s->cref->conn, s->sess);
	conn_release(s->cref);
	free(s);
}

static void stamp_attachments(CMVideoFormatDescriptionRef formatDesc, const dh_vdec_frame *f, CVPixelBufferRef pixbuf)
{
	CFDictionaryRef ext = formatDesc ? CMFormatDescriptionGetExtensions(formatDesc) : NULL;
	CFStringRef keys[3] = { kCVImageBufferColorPrimariesKey, kCVImageBufferTransferFunctionKey, kCVImageBufferYCbCrMatrixKey };
	uint32_t codes[3] = { f->cicp_primaries, f->cicp_transfer, f->cicp_matrix };
	for (int i = 0; i < 3; i++) {
		CFTypeRef v = ext ? CFDictionaryGetValue(ext, keys[i]) : NULL;
		if (v) CVBufferSetAttachment((CVBufferRef)pixbuf, keys[i], v, kCVAttachmentMode_ShouldPropagate);
		if (codes[i] == 0 || codes[i] > 255u) continue;
		CFStringRef cs = i == 0 ? CVColorPrimariesGetStringForIntegerCodePoint((int32_t)codes[i])
			: i == 1 ? CVTransferFunctionGetStringForIntegerCodePoint((int32_t)codes[i])
			: CVYCbCrMatrixGetStringForIntegerCodePoint((int32_t)codes[i]);
		if (cs) CVBufferSetAttachment((CVBufferRef)pixbuf, keys[i], cs, kCVAttachmentMode_ShouldPropagate);
	}
}

static OSStatus copy_nv12_checked(vt_dh_session *s, const dh_vdec_frame *f, CVPixelBufferRef pixbuf, bool planar420)
{
	uint32_t w = f->w, h = f->h, uvW = (w + 1u) / 2u, uvRow = uvW * 2u, uvH = (h + 1u) / 2u;
	uint8_t *dstY = (uint8_t *)CVPixelBufferGetBaseAddressOfPlane(pixbuf, 0);
	size_t dstSY = CVPixelBufferGetBytesPerRowOfPlane(pixbuf, 0);
	if (!dstY || dstSY < w) return kVTVideoDecoderMalfunctionErr;
	uint8_t *dstU = NULL, *dstV = NULL, *dstUV = NULL;
	size_t dstSU = 0, dstSV = 0, dstSUV = 0;
	if (planar420) {
		dstU = (uint8_t *)CVPixelBufferGetBaseAddressOfPlane(pixbuf, 1);
		dstV = (uint8_t *)CVPixelBufferGetBaseAddressOfPlane(pixbuf, 2);
		dstSU = CVPixelBufferGetBytesPerRowOfPlane(pixbuf, 1); dstSV = CVPixelBufferGetBytesPerRowOfPlane(pixbuf, 2);
		if (!dstU || !dstV || dstSU < uvW || dstSV < uvW) return kVTVideoDecoderMalfunctionErr;
	} else {
		dstUV = (uint8_t *)CVPixelBufferGetBaseAddressOfPlane(pixbuf, 1);
		dstSUV = CVPixelBufferGetBytesPerRowOfPlane(pixbuf, 1);
		if (!dstUV || dstSUV < uvRow) return kVTVideoDecoderMalfunctionErr;
	}

	uint64_t yBytes = (uint64_t)w * h, total = yBytes + (uint64_t)uvRow * uvH;
	uint8_t *tmp = total <= UINT32_MAX ? (uint8_t *)malloc((size_t)total) : NULL;
	if (!tmp) return kVTAllocationFailedErr;

	dh_plane_layout lay = { .n_planes = 2, .dst_offset = { 0, (uint32_t)yBytes }, .bytes_per_row = { w, uvRow } };
	if (dh_vdec_copy_frame(s->cref->conn, s->sess, f->slot, tmp, (uint32_t)total, &lay) != DH_OK) {
		free(tmp);
		return kVTVideoDecoderMalfunctionErr;
	}
	for (uint32_t y = 0; y < h; y++) memcpy(dstY + (size_t)y * dstSY, tmp + (size_t)y * w, w);

	const uint8_t *srcUV = tmp + yBytes;
	if (planar420) {
		for (uint32_t y = 0; y < uvH; y++) {
			const uint8_t *sr = srcUV + (size_t)y * uvRow;
			for (uint32_t x = 0; x < uvW; x++) { dstU[(size_t)y * dstSU + x] = sr[2u * x]; dstV[(size_t)y * dstSV + x] = sr[2u * x + 1u]; }
		}
	} else {
		for (uint32_t y = 0; y < uvH; y++) memcpy(dstUV + (size_t)y * dstSUV, srcUV + (size_t)y * uvRow, uvRow);
	}
	free(tmp);
	return noErr;
}

static OSStatus copy_frame_to_pixbuf(vt_dh_session *s, const dh_vdec_frame *f, OSType outputFormat,
	CMVideoFormatDescriptionRef formatDesc, vt_dh_alloc_buf_fn allocBuf, void *ctx, CVPixelBufferRef *out)
{
	*out = NULL;
	CVPixelBufferRef pixbuf = NULL;
	OSStatus st = allocBuf(ctx, f->w, f->h, outputFormat, &pixbuf);
	if (st != noErr || !pixbuf) return st != noErr ? st : kVTAllocationFailedErr;

	if (f->pixel_format == DH_VPIX_BGRA && f->n_planes == 1 &&
	    (outputFormat == kCVPixelFormatType_32BGRA || outputFormat == kCVPixelFormatType_32ARGB)) {
		uint8_t *dst = (uint8_t *)CVPixelBufferGetBaseAddress(pixbuf);
		size_t stride = CVPixelBufferGetBytesPerRow(pixbuf);
		uint64_t bytes = (uint64_t)stride * f->h;
		dh_plane_layout lay = { .n_planes = 1, .dst_offset = { 0 }, .bytes_per_row = { (uint32_t)stride } };
		if (!dst || stride > UINT32_MAX || bytes > UINT32_MAX || stride < (uint64_t)f->w * 4u ||
		    dh_vdec_copy_frame(s->cref->conn, s->sess, f->slot, dst, (uint32_t)bytes, &lay) != DH_OK) {
			st = kVTVideoDecoderMalfunctionErr;
		} else if (outputFormat == kCVPixelFormatType_32ARGB) {
			for (uint32_t y = 0; y < f->h; y++) {
				uint8_t *row = dst + (size_t)y * stride;
				for (uint32_t x = 0; x < f->w; x++) {
					uint8_t b = row[4u * x], g = row[4u * x + 1u], r = row[4u * x + 2u], a = row[4u * x + 3u];
					row[4u * x] = a; row[4u * x + 1u] = r; row[4u * x + 2u] = g; row[4u * x + 3u] = b;
				}
			}
		}
	} else if ((f->pixel_format == DH_VPIX_420V || f->pixel_format == DH_VPIX_420F) && f->n_planes == 2) {
		st = copy_nv12_checked(s, f, pixbuf, outputFormat == kCVPixelFormatType_420YpCbCr8Planar);
	} else {
		st = kVTVideoDecoderUnsupportedDataFormatErr;
	}

	CVPixelBufferUnlockBaseAddress(pixbuf, 0);
	if (st != noErr) { CVPixelBufferRelease(pixbuf); return st; }
	stamp_attachments(formatDesc, f, pixbuf);
	*out = pixbuf;
	return noErr;
}

static OSStatus handle_one_frame(vt_dh_session *s, const dh_vdec_frame *f, OSType outputFormat,
	CMVideoFormatDescriptionRef formatDesc, vt_dh_alloc_buf_fn allocBuf, vt_dh_deliver_fn deliver,
	void *ctx, bool waitBarrier, uint64_t wantBarrier, bool *barrierHit)
{
	uint64_t tok = dh_u64(f->token_lo, f->token_hi);
	bool term = (f->flags & DH_VFF_TERMINAL) != 0;
	if (term) s->terminal = true;

	if (f->kind == DH_VFRAME_BARRIER) {
		if (waitBarrier && tok == wantBarrier) *barrierHit = true;
		return term ? kVTVideoDecoderMalfunctionErr : noErr;
	}
	if (f->kind == DH_VFRAME_DROPPED) {
		if (term) return kVTVideoDecoderMalfunctionErr;
		if (f->status == DH_OK && f->host_status == 0) {
			deliver(ctx, (int64_t)tok, noErr, true, NULL);
			return noErr;
		}
		OSStatus err = f->host_status ? (OSStatus)f->host_status
			: (f->status == DH_E_INVAL ? kVTVideoDecoderBadDataErr : kVTVideoDecoderMalfunctionErr);
		deliver(ctx, (int64_t)tok, err, false, NULL);
		return noErr;
	}
	if (f->kind != DH_VFRAME_FRAME) return kVTVideoDecoderMalfunctionErr;

	CVPixelBufferRef pixbuf = NULL;
	OSStatus st = copy_frame_to_pixbuf(s, f, outputFormat, formatDesc, allocBuf, ctx, &pixbuf);
	(void)dh_vdec_release(s->cref->conn, s->sess, f->slot);
	deliver(ctx, (int64_t)tok, st, false, st == noErr ? pixbuf : NULL);
	return term ? kVTVideoDecoderMalfunctionErr : noErr;
}

OSStatus vt_dh_poll_frames(vt_dh_session *s, OSType outputFormat, CMVideoFormatDescriptionRef formatDesc,
	vt_dh_alloc_buf_fn allocBuf, vt_dh_deliver_fn deliver, void *ctx, uint32_t firstTimeoutUs)
{
	for (bool first = true;; first = false) {
		dh_vdec_frame f;
		int32_t r = dh_vdec_next(s->cref->conn, s->sess, &f, first ? firstTimeoutUs : 0);
		if (r == DH_E_TIMEOUT) return noErr;
		if (r != DH_OK) return kVTVideoDecoderMalfunctionErr;
		OSStatus st = handle_one_frame(s, &f, outputFormat, formatDesc, allocBuf, deliver, ctx, false, 0, NULL);
		if (st != noErr) return st;
	}
}

static OSStatus submit_with_poll(vt_dh_session *s, const dh_vdec_record *rec, const uint8_t *data, uint32_t len,
	bool isFlush, uint64_t bar, OSType outputFormat, CMVideoFormatDescriptionRef formatDesc,
	vt_dh_alloc_buf_fn allocBuf, vt_dh_deliver_fn deliver, void *ctx, uint64_t start)
{
	for (;;) {
		int32_t r = isFlush ? dh_vdec_flush(s->cref->conn, s->sess, (uint32_t)bar, (uint32_t)(bar >> 32), 5000u)
			: dh_vdec_submit(s->cref->conn, s->sess, rec, data, len, 5000u);
		if (r == DH_OK) return noErr;
		if (r != DH_E_TIMEOUT) return r == DH_E_TOO_BIG ? kVTParameterErr : kVTVideoDecoderMalfunctionErr;
		OSStatus st = vt_dh_poll_frames(s, outputFormat, formatDesc, allocBuf, deliver, ctx, 5000u);
		if (st != noErr) return st;
		if (now_ns() - start >= VT_DH_DEADLINE_NS) return kVTVideoDecoderMalfunctionErr;
	}
}

OSStatus vt_dh_submit(vt_dh_session *s, const uint8_t *data, size_t len, CMTime pts, CMTime dts, CMTime dur,
	bool keyframe, int64_t opaqueId, OSType outputFormat, CMVideoFormatDescriptionRef formatDesc,
	vt_dh_alloc_buf_fn allocBuf, vt_dh_deliver_fn deliver, void *ctx)
{
	if (!s || s->terminal) return kVTVideoDecoderMalfunctionErr;
	if (!data || len == 0 || len > UINT32_MAX) return kVTParameterErr;

	dh_vdec_record rec = { .len = (uint32_t)len, .flags = keyframe ? DH_VREC_KEYFRAME : 0 };
	dh_set_u64(&rec.token_lo, &rec.token_hi, (uint64_t)opaqueId);
	if (CMTIME_IS_NUMERIC(pts) && pts.timescale > 0) {
		rec.timescale = (uint32_t)pts.timescale;
		dh_set_u64(&rec.pts_lo, &rec.pts_hi, (uint64_t)pts.value);
		CMTime ds = (CMTIME_IS_NUMERIC(dts) && dts.timescale > 0)
			? CMTimeConvertScale(dts, pts.timescale, kCMTimeRoundingMethod_Default) : pts;
		dh_set_u64(&rec.dts_lo, &rec.dts_hi, (uint64_t)(CMTIME_IS_NUMERIC(ds) ? ds.value : pts.value));
		if (CMTIME_IS_NUMERIC(dur) && dur.timescale > 0) {
			CMTime dr = CMTimeConvertScale(dur, pts.timescale, kCMTimeRoundingMethod_Default);
			if (CMTIME_IS_NUMERIC(dr)) dh_set_u64(&rec.dur_lo, &rec.dur_hi, (uint64_t)dr.value);
		}
	}

	OSStatus st = vt_dh_poll_frames(s, outputFormat, formatDesc, allocBuf, deliver, ctx, 0);
	if (st != noErr) return st;
	st = submit_with_poll(s, &rec, data, (uint32_t)len, false, 0, outputFormat, formatDesc, allocBuf, deliver, ctx, now_ns());
	if (st != noErr) return st;
	return vt_dh_poll_frames(s, outputFormat, formatDesc, allocBuf, deliver, ctx, 0);
}

OSStatus vt_dh_drain(vt_dh_session *s, OSType outputFormat, CMVideoFormatDescriptionRef formatDesc,
	vt_dh_alloc_buf_fn allocBuf, vt_dh_deliver_fn deliver, void *ctx)
{
	if (!s) return kVTParameterErr;
	if (s->terminal) return kVTVideoDecoderMalfunctionErr;
	uint64_t bar = ++s->next_barrier, start = now_ns();
	OSStatus st = submit_with_poll(s, NULL, NULL, 0, true, bar, outputFormat, formatDesc, allocBuf, deliver, ctx, start);
	if (st != noErr) return st;
	for (bool hit = false; !hit;) {
		dh_vdec_frame f;
		int32_t r = dh_vdec_next(s->cref->conn, s->sess, &f, 100000u);
		if (r == DH_E_TIMEOUT) {
			if (now_ns() - start >= VT_DH_DEADLINE_NS) return kVTVideoDecoderMalfunctionErr;
			continue;
		}
		if (r != DH_OK) return kVTVideoDecoderMalfunctionErr;
		st = handle_one_frame(s, &f, outputFormat, formatDesc, allocBuf, deliver, ctx, true, bar, &hit);
		if (st != noErr) return st;
	}
	return noErr;
}
