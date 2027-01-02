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

/*
 * VTCompressionSession: H.264 and HEVC encoding on top of the host libavcodec (libx264 / libx265, or an encoder of
 * the host's video hardware when the encoder specification asks for one), in the same way VTDecompressionSession
 * decodes through it. Frames are converted to planar 4:2:0 (or NV12 for a hardware encoder that takes only that),
 * encoded on a per-session serial queue, and handed to the client as CMSampleBuffers whose format description
 * carries an avcC / hvcC atom and whose data is length-prefixed (AVCC style).
 */

#include <VideoToolbox/VideoToolbox.h>
#include <CoreFoundation/CoreFoundation.h>
#include <CoreFoundation/CFRuntime.h>
#include <CoreMedia/CoreMedia.h>
#include <CoreVideo/CoreVideo.h>
#include <Block.h>
#include <dispatch/dispatch.h>
#include <pthread.h>
#include <libavcodec/avcodec.h>
#include <libavutil/avutil.h>
#include <libavutil/opt.h>
#include <libavutil/log.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

#include "VTCompressionInternal.h"

#define kVTEncoderID_H264 CFSTR("com.apple.videotoolbox.videoencoder.h264")
#define kVTEncoderID_HEVC CFSTR("com.apple.videotoolbox.videoencoder.hevc.vcp")
/* The IDs under which macOS lists its hardware encoders, as VTCopyVideoEncoderList output posted publicly shows them. */
#define kVTEncoderID_H264_HW CFSTR("com.apple.videotoolbox.videoencoder.ave.avc")
#define kVTEncoderID_HEVC_HW CFSTR("com.apple.videotoolbox.videoencoder.ave.hevc")

typedef VTCompressionSessionRef VTCS;

#pragma mark - Types

#define PTS_RING 256
/* The source buffers of 8K video are 118 MB each: the encoder takes this many, a caller of EncodeFrame waits for the rest. */
#define MAX_QUEUED_FRAMES 3

typedef struct EncItem {
	CVPixelBufferRef pixelBuffer;
	CMTime pts;
	CMTime duration;
	void *refcon;
	bool forceKey;
	VTCompressionOutputHandler handler;
	int64_t seq;
	struct EncItem *next;
} EncItem;

struct OpaqueVTCompressionSession {
	CFRuntimeBase base;

	int32_t width, height;
	CMVideoCodecType codecType;
	enum AVCodecID codecId;
	const AVCodec *codec;
	bool hardware; /* the codec is an encoder of the host's video hardware */
	bool hardwareRequired;
	bool lowLatency; /* the specification asks for the low-latency rate control */
	enum AVPixelFormat pixFmt; /* the frame format the encoder takes: planar 4:2:0 or NV12 */

	VTCompressionOutputCallback callback;
	void *callbackRefCon;
	CFAllocatorRef dataAllocator;

	OSType sourceFormat;
	CVPixelBufferPoolRef pool;

	dispatch_queue_t queue;
	dispatch_semaphore_t slots; /* frames waiting to be converted: bounds the memory of the source buffers */

	pthread_mutex_t lock; /* protects the fields below up to "queue-only" */
	bool invalidated;
	bool propsDirty; /* a changed property needs a new encoder instance */
	bool rateDirty; /* the bit rate or the frame rate changed: the running encoder takes them */
	CFMutableDictionaryRef props;

	/* queue-only state */
	AVCodecContext *avctx;
	AVFrame *frame;
	AVPacket *packet;
	VTPixelTransferSessionRef transfer; /* for converting to the size and format of the encoder */
	CFDictionaryRef transferProperties;
	CVPixelBufferRef transferred; /* its latest image, in the size of the session */
	CMVideoFormatDescriptionRef formatDesc;
	EncItem *pendHead, *pendTail;
	/* Presentation times of the latest frames by sequence number, for the decode times of the packets. */
	CMTime ptsRing[PTS_RING];
	int64_t nextSeq;
	double encoderFrameRate; /* the frame rate that the current encoder instance counts with */
	bool formatStale; /* the encoder instance is new: its parameter sets may differ from those of formatDesc */
	int64_t encoderBaseSeq; /* the sequence number of the first frame of the current encoder instance */
	bool fullRange;
	bool rangeSelected;
};

static int queueKey;

#pragma mark - Codec availability

static const AVCodec *find_encoder(enum AVCodecID id)
{
	if (!VTFFmpegAvailable())
		return NULL;
	if (id == AV_CODEC_ID_H264) {
		const AVCodec *c = avcodec_find_encoder_by_name("libx264");
		return c ? c : avcodec_find_encoder_by_name("libopenh264");
	}
	if (id == AV_CODEC_ID_HEVC)
		return avcodec_find_encoder_by_name("libx265");
	return NULL;
}

static enum AVCodecID codec_id_for(CMVideoCodecType t)
{
	if (t == kCMVideoCodecType_H264) return AV_CODEC_ID_H264;
	if (t == kCMVideoCodecType_HEVC) return AV_CODEC_ID_HEVC;
	return AV_CODEC_ID_NONE;
}

static CFStringRef encoder_id_for(CMVideoCodecType t, bool hardware)
{
	if (hardware)
		return t == kCMVideoCodecType_HEVC ? kVTEncoderID_HEVC_HW : kVTEncoderID_H264_HW;
	return t == kCMVideoCodecType_HEVC ? kVTEncoderID_HEVC : kVTEncoderID_H264;
}

/*
 * Encoders of the host's video hardware in libavcodec that take frames in system memory, so that the session feeds
 * them like the software encoders. One that opens on this host serves the hardware encoder of VideoToolbox.
 */
typedef struct HardwareEncoder {
	pthread_once_t once;
	const char *const *names;
	const AVCodec *codec;
	enum AVPixelFormat pixFmt;
} HardwareEncoder;

static const char *const hwNamesH264[] = { "h264_nvenc", "h264_amf", "h264_qsv", "h264_v4l2m2m", NULL };
static const char *const hwNamesHEVC[] = { "hevc_nvenc", "hevc_amf", "hevc_qsv", "hevc_v4l2m2m", NULL };
static HardwareEncoder hwH264 = { PTHREAD_ONCE_INIT, hwNamesH264, NULL, AV_PIX_FMT_NONE };
static HardwareEncoder hwHEVC = { PTHREAD_ONCE_INIT, hwNamesHEVC, NULL, AV_PIX_FMT_NONE };

/* The side of the frames that an encoder gets: an even number, and not below its smallest one. */
static int coded_side(const AVCodec *codec, int32_t side)
{
	int smallest = strcmp(codec->name, "libx264") == 0 ? 2 : 16;
	return side < smallest ? smallest : (side + 1) & ~1;
}

/*
 * Whether an encoder opens with a picture size and a frame format; a hardware encoder fails here when the host has no
 * such device.
 */
static bool encoder_opens(const AVCodec *codec, int width, int height, enum AVPixelFormat fmt)
{
	/* The encoders explain a failure on stderr. A library reports such things in its results only, so this silences
	 * FFmpeg as the other frameworks do before they use it (the level is process-wide). */
	av_log_set_level(AV_LOG_QUIET);
	AVCodecContext *c = avcodec_alloc_context3(codec);
	if (c == NULL)
		return false;
	c->width = coded_side(codec, width);
	c->height = coded_side(codec, height);
	c->pix_fmt = fmt;
	c->time_base = (AVRational){ 1, 30 };
	c->framerate = (AVRational){ 30, 1 };
	c->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
	c->log_level_offset = 8;
	av_opt_set(c->priv_data, "x265-params", "log-level=none", 0);
	int r = avcodec_open2(c, codec, NULL);
	avcodec_free_context(&c);
	return r >= 0;
}

static void probe_hardware(HardwareEncoder *hw)
{
	for (int i = 0; hw->names[i] != NULL; i++) {
		const AVCodec *c = avcodec_find_encoder_by_name(hw->names[i]);
		if (c == NULL)
			continue;
		if (encoder_opens(c, 640, 480, AV_PIX_FMT_YUV420P)) {
			hw->codec = c;
			hw->pixFmt = AV_PIX_FMT_YUV420P;
			return;
		}
		if (encoder_opens(c, 640, 480, AV_PIX_FMT_NV12)) {
			hw->codec = c;
			hw->pixFmt = AV_PIX_FMT_NV12;
			return;
		}
	}
}

static void probe_hardware_h264(void) { probe_hardware(&hwH264); }
static void probe_hardware_hevc(void) { probe_hardware(&hwHEVC); }

static const AVCodec *find_hardware_encoder(enum AVCodecID id, enum AVPixelFormat *pixFmtOut)
{
	if (!VTFFmpegAvailable())
		return NULL;
	HardwareEncoder *hw;
	if (id == AV_CODEC_ID_H264) {
		hw = &hwH264;
		pthread_once(&hw->once, probe_hardware_h264);
	} else if (id == AV_CODEC_ID_HEVC) {
		hw = &hwHEVC;
		pthread_once(&hw->once, probe_hardware_hevc);
	} else {
		return NULL;
	}
	if (pixFmtOut != NULL)
		*pixFmtOut = hw->pixFmt;
	return hw->codec;
}

static bool spec_bool(CFDictionaryRef specification, CFStringRef key, bool *value)
{
	CFTypeRef v = specification != NULL ? CFDictionaryGetValue(specification, key) : NULL;
	if (v == NULL || CFGetTypeID(v) != CFBooleanGetTypeID())
		return false;
	*value = CFBooleanGetValue(v);
	return true;
}

typedef struct EncoderChoice {
	const AVCodec *codec;
	bool hardware;
	bool hardwareRequired;
	enum AVPixelFormat pixFmt;
} EncoderChoice;

static OSStatus select_software_encoder(enum AVCodecID id, EncoderChoice *out)
{
	const AVCodec *codec = find_encoder(id);
	if (codec == NULL)
		return kVTCouldNotFindVideoEncoderErr;
	*out = (EncoderChoice){ .codec = codec, .pixFmt = AV_PIX_FMT_YUV420P };
	return noErr;
}

/*
 * The encoder that serves a codec type and an encoder specification. A hardware encoder is used when the specification
 * requires or enables one and the host has one; a required one that the host lacks fails the call as documented.
 */
static OSStatus select_encoder(CMVideoCodecType codecType, CFDictionaryRef specification, EncoderChoice *out)
{
	enum AVCodecID id = codec_id_for(codecType);
	if (id == AV_CODEC_ID_NONE)
		return kVTCouldNotFindVideoEncoderErr;

	bool require = false, enable = false;
	spec_bool(specification, kVTVideoEncoderSpecification_RequireHardwareAcceleratedVideoEncoder, &require);
	spec_bool(specification, kVTVideoEncoderSpecification_EnableHardwareAcceleratedVideoEncoder, &enable);
	CFTypeRef eid = specification != NULL ? CFDictionaryGetValue(specification, kVTVideoEncoderSpecification_EncoderID) : NULL;
	if (eid != NULL) {
		if (CFEqual(eid, encoder_id_for(codecType, true)))
			require = true;
		else if (!CFEqual(eid, encoder_id_for(codecType, false)) || require)
			return kVTCouldNotFindVideoEncoderErr;
	}

	if (require || enable) {
		enum AVPixelFormat fmt;
		const AVCodec *hw = find_hardware_encoder(id, &fmt);
		if (hw != NULL) {
			out->codec = hw;
			out->hardware = true;
			out->hardwareRequired = require;
			out->pixFmt = fmt;
			return noErr;
		}
		if (require)
			return kVTCouldNotFindVideoEncoderErr;
	}

	return select_software_encoder(id, out);
}

/*
 * Replaces an encoder that does not take the picture size, or fails if no other one takes it. Opening an encoder takes a
 * while (0.1 s and more for a hardware one), so this looks only at sizes that an encoder may refuse, and leaves it to
 * open_encoder to replace a hardware encoder that is not required.
 */
static OSStatus select_encoder_for_size(CMVideoCodecType codecType, int32_t width, int32_t height, EncoderChoice *choice)
{
	int32_t shorter = width < height ? width : height, longer = width < height ? height : width;
	if (longer <= 8192 && !(choice->hardwareRequired && (shorter < 256 || longer > 4096)))
		return noErr;
	if (encoder_opens(choice->codec, width, height, choice->pixFmt))
		return noErr;
	if (choice->hardware && !choice->hardwareRequired && select_software_encoder(codec_id_for(codecType), choice) == noErr
		&& encoder_opens(choice->codec, width, height, choice->pixFmt))
		return noErr;
	return kVTCouldNotFindVideoEncoderErr;
}

OSStatus VTCopyVideoEncoderList(CFDictionaryRef options, CFArrayRef *listOfVideoEncodersOut)
{
	if (listOfVideoEncodersOut == NULL)
		return kVTParameterErr;
	*listOfVideoEncodersOut = NULL;
	CFMutableArrayRef list = CFArrayCreateMutable(kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
	if (list == NULL)
		return kVTAllocationFailedErr;

	for (int i = 0; i < 4; i++) {
		CMVideoCodecType type = (i & 1) == 0 ? kCMVideoCodecType_H264 : kCMVideoCodecType_HEVC;
		bool hardware = i >= 2;
		if (hardware ? find_hardware_encoder(codec_id_for(type), NULL) == NULL : find_encoder(codec_id_for(type)) == NULL)
			continue;
		int32_t t32 = (int32_t)type;
		int32_t rating = hardware ? 400 : (type == kCMVideoCodecType_H264 ? 200 : 0);
		CFNumberRef typeNum = CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt32Type, &t32);
		CFNumberRef ratingNum = CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt32Type, &rating);
		CFMutableDictionaryRef d = CFDictionaryCreateMutable(kCFAllocatorDefault, 0,
			&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
		CFStringRef name = type == kCMVideoCodecType_H264 ? CFSTR("H.264") : CFSTR("HEVC");
		CFStringRef encoderName;
		if (hardware)
			encoderName = type == kCMVideoCodecType_H264 ? CFSTR("Apple H.264 (HW)") : CFSTR("Apple HEVC (HW)");
		else
			encoderName = type == kCMVideoCodecType_H264 ? CFSTR("Apple H.264 (SW)") : CFSTR("Apple HEVC (SW)");
		CFDictionarySetValue(d, kVTVideoEncoderList_CodecType, typeNum);
		CFDictionarySetValue(d, kVTVideoEncoderList_CodecName, name);
		CFDictionarySetValue(d, kVTVideoEncoderList_DisplayName, name);
		CFDictionarySetValue(d, kVTVideoEncoderList_EncoderID, encoder_id_for(type, hardware));
		CFDictionarySetValue(d, kVTVideoEncoderList_EncoderName, encoderName);
		CFDictionarySetValue(d, kVTVideoEncoderList_PerformanceRating, ratingNum);
		if (hardware)
			CFDictionarySetValue(d, kVTVideoEncoderList_IsHardwareAccelerated, kCFBooleanTrue);
		if (type == kCMVideoCodecType_HEVC && !hardware) {
			int32_t q = 100;
			CFNumberRef qn = CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt32Type, &q);
			CFDictionarySetValue(d, kVTVideoEncoderList_QualityRating, qn);
			CFRelease(qn);
		}
		CFArrayAppendValue(list, d);
		CFRelease(d);
		CFRelease(typeNum);
		CFRelease(ratingNum);
	}
	*listOfVideoEncodersOut = list;
	return noErr;
}

#pragma mark - Annex B / NAL helpers

typedef struct Nal {
	const uint8_t *data;
	size_t size;
} Nal;

/* Splits an Annex B buffer into NAL units (start codes stripped). Returns the count found (capped at max). */
static size_t split_annexb(const uint8_t *buf, size_t size, Nal *out, size_t max)
{
	size_t n = 0, i = 0;
	long start = -1;
	while (i + 3 <= size) {
		if (buf[i] == 0 && buf[i + 1] == 0 && buf[i + 2] == 1) {
			if (start >= 0 && n < max) {
				size_t end = i;
				while (end > (size_t)start && buf[end - 1] == 0)
					end--;
				out[n].data = buf + start;
				out[n].size = end - start;
				n++;
			}
			start = (long)(i + 3);
			i += 3;
		} else {
			i++;
		}
	}
	if (start >= 0 && n < max && (size_t)start < size) {
		out[n].data = buf + start;
		out[n].size = size - start;
		n++;
	}
	return n;
}

static size_t count_nals(const uint8_t *buf, size_t size)
{
	size_t n = 0;
	for (size_t i = 0; i + 3 <= size; i++) {
		if (buf[i] == 0 && buf[i + 1] == 0 && buf[i + 2] == 1) {
			n++;
			i += 2;
		}
	}
	return n;
}

static void put16(uint8_t *p, unsigned v) { p[0] = v >> 8; p[1] = v; }

/* Annex B -> 4-byte length prefixed. Returns malloc'd buffer. */
static uint8_t *annexb_to_avcc(const uint8_t *buf, size_t size, size_t *outSize)
{
	size_t cnt = count_nals(buf, size);
	Nal *nals = calloc(cnt + 1, sizeof(Nal));
	if (nals == NULL)
		return NULL;
	cnt = split_annexb(buf, size, nals, cnt);
	size_t total = 0;
	for (size_t i = 0; i < cnt; i++)
		total += 4 + nals[i].size;
	uint8_t *out = malloc(total ? total : 1);
	if (out != NULL) {
		size_t p = 0;
		for (size_t i = 0; i < cnt; i++) {
			out[p] = nals[i].size >> 24; out[p + 1] = nals[i].size >> 16;
			out[p + 2] = nals[i].size >> 8; out[p + 3] = nals[i].size;
			memcpy(out + p + 4, nals[i].data, nals[i].size);
			p += 4 + nals[i].size;
		}
		*outSize = total;
	}
	free(nals);
	return out;
}

/* Builds an avcC record from the SPS/PPS units found in an Annex B buffer. */
static CFDataRef build_avcc(const uint8_t *buf, size_t size)
{
	size_t cnt = count_nals(buf, size);
	if (cnt == 0)
		return NULL;
	Nal *nals = calloc(cnt, sizeof(Nal));
	if (nals == NULL)
		return NULL;
	cnt = split_annexb(buf, size, nals, cnt);
	size_t spsN = 0, ppsN = 0, len = 7;
	const Nal *firstSps = NULL;
	for (size_t i = 0; i < cnt; i++) {
		if (nals[i].size == 0)
			continue;
		int t = nals[i].data[0] & 0x1f;
		if (t == 7 && spsN < 31) { spsN++; len += 2 + nals[i].size; if (!firstSps) firstSps = &nals[i]; }
		else if (t == 8 && ppsN < 255) { ppsN++; len += 2 + nals[i].size; }
	}
	CFDataRef result = NULL;
	if (firstSps != NULL && firstSps->size >= 4 && ppsN > 0) {
		uint8_t *rec = malloc(len);
		if (rec != NULL) {
			size_t p = 0;
			rec[p++] = 1;
			rec[p++] = firstSps->data[1];
			rec[p++] = firstSps->data[2];
			rec[p++] = firstSps->data[3];
			rec[p++] = 0xff;
			rec[p++] = 0xe0 | spsN;
			for (size_t i = 0; i < cnt; i++)
				if (nals[i].size && (nals[i].data[0] & 0x1f) == 7) { put16(rec + p, nals[i].size); p += 2; memcpy(rec + p, nals[i].data, nals[i].size); p += nals[i].size; }
			rec[p++] = ppsN;
			for (size_t i = 0; i < cnt; i++)
				if (nals[i].size && (nals[i].data[0] & 0x1f) == 8) { put16(rec + p, nals[i].size); p += 2; memcpy(rec + p, nals[i].data, nals[i].size); p += nals[i].size; }
			result = CFDataCreate(kCFAllocatorDefault, rec, p);
			free(rec);
		}
	}
	free(nals);
	return result;
}

typedef struct BitReader {
	const uint8_t *d;
	size_t size, pos; /* bit position */
	bool bad;
} BitReader;

static unsigned br_bit(BitReader *r)
{
	if (r->pos >= r->size * 8) { r->bad = true; return 0; }
	unsigned v = (r->d[r->pos >> 3] >> (7 - (r->pos & 7))) & 1;
	r->pos++;
	return v;
}

static uint32_t br_ue(BitReader *r)
{
	int zeros = 0;
	while (!r->bad && br_bit(r) == 0 && zeros < 32)
		zeros++;
	uint32_t v = 0;
	for (int i = 0; i < zeros; i++)
		v = (v << 1) | br_bit(r);
	return (1u << zeros) - 1 + v;
}

/* Removes emulation prevention bytes. */
static uint8_t *unescape_rbsp(const uint8_t *d, size_t n, size_t *outN)
{
	uint8_t *o = malloc(n ? n : 1);
	if (o == NULL)
		return NULL;
	size_t k = 0;
	for (size_t i = 0; i < n; i++) {
		if (i >= 2 && d[i] == 3 && d[i - 1] == 0 && d[i - 2] == 0)
			continue;
		o[k++] = d[i];
	}
	*outN = k;
	return o;
}

static CFDataRef build_hvcc(const uint8_t *buf, size_t size)
{
	size_t cnt = count_nals(buf, size);
	if (cnt == 0)
		return NULL;
	Nal *nals = calloc(cnt, sizeof(Nal));
	if (nals == NULL)
		return NULL;
	cnt = split_annexb(buf, size, nals, cnt);

	static const int types[3] = { 32, 33, 34 };
	size_t counts[3] = { 0, 0, 0 }, len = 23;
	const Nal *sps = NULL;
	for (size_t i = 0; i < cnt; i++) {
		if (nals[i].size < 3)
			continue;
		int t = (nals[i].data[0] >> 1) & 0x3f;
		for (int k = 0; k < 3; k++)
			if (t == types[k] && counts[k] < 65535) {
				counts[k]++;
				len += 2 + nals[i].size + (counts[k] == 1 ? 3 : 0);
				if (t == 33 && !sps) sps = &nals[i];
			}
	}
	CFDataRef result = NULL;
	if (sps != NULL && sps->size > 15 && counts[2] > 0) {
		size_t rn = 0;
		uint8_t *rbsp = unescape_rbsp(sps->data + 2, sps->size - 2, &rn);
		uint8_t *rec = malloc(len);
		if (rbsp != NULL && rec != NULL && rn >= 13) {
			int subLayers = (rbsp[0] >> 1) & 7;
			unsigned chroma = 1, bitDepthY = 8, bitDepthC = 8;
			if (subLayers == 0) {
				BitReader r = { rbsp, rn, 13 * 8, false };
				br_ue(&r);
				chroma = br_ue(&r);
				if (chroma == 3) br_bit(&r);
				br_ue(&r); br_ue(&r);
				if (br_bit(&r)) { br_ue(&r); br_ue(&r); br_ue(&r); br_ue(&r); }
				bitDepthY = br_ue(&r) + 8;
				bitDepthC = br_ue(&r) + 8;
				if (r.bad || chroma > 3 || bitDepthY > 16 || bitDepthC > 16) { chroma = 1; bitDepthY = bitDepthC = 8; }
			}
			size_t p = 0;
			rec[p++] = 1;
			rec[p++] = rbsp[1];
			memcpy(rec + p, rbsp + 2, 4); p += 4;
			memcpy(rec + p, rbsp + 6, 6); p += 6;
			rec[p++] = rbsp[12];
			put16(rec + p, 0xf000); p += 2;
			rec[p++] = 0xfc;
			rec[p++] = 0xfc | chroma;
			rec[p++] = 0xf8 | (bitDepthY - 8);
			rec[p++] = 0xf8 | (bitDepthC - 8);
			put16(rec + p, 0); p += 2;
			rec[p++] = ((subLayers + 1) << 3) | ((rbsp[0] & 1) << 2) | 3;
			int arrays = (counts[0] > 0) + (counts[1] > 0) + (counts[2] > 0);
			rec[p++] = arrays;
			for (int k = 0; k < 3; k++) {
				if (counts[k] == 0)
					continue;
				rec[p++] = 0x80 | types[k];
				put16(rec + p, counts[k]); p += 2;
				for (size_t i = 0; i < cnt; i++)
					if (nals[i].size >= 3 && ((nals[i].data[0] >> 1) & 0x3f) == types[k]) {
						put16(rec + p, nals[i].size); p += 2;
						memcpy(rec + p, nals[i].data, nals[i].size); p += nals[i].size;
					}
			}
			result = CFDataCreate(kCFAllocatorDefault, rec, p);
		}
		free(rbsp);
		free(rec);
	}
	free(nals);
	return result;
}

#pragma mark - Properties

static bool profile_level_valid(CMVideoCodecType codec, CFStringRef s)
{
	char buf[64];
	if (!CFStringGetCString(s, buf, sizeof(buf), kCFStringEncodingUTF8))
		return false;
	if (codec == kCMVideoCodecType_HEVC)
		return !strcmp(buf, "HEVC_Main_AutoLevel") || !strcmp(buf, "HEVC_Main10_AutoLevel");
	const char *rest = NULL;
	if (!strncmp(buf, "H264_Baseline_", 14)) rest = buf + 14;
	else if (!strncmp(buf, "H264_Main_", 10)) rest = buf + 10;
	else if (!strncmp(buf, "H264_High_", 10)) rest = buf + 10;
	else if (!strcmp(buf, "H264_ConstrainedBaseline_AutoLevel") || !strcmp(buf, "H264_ConstrainedHigh_AutoLevel"))
		return true;
	if (rest == NULL)
		return false;
	if (!strcmp(rest, "AutoLevel"))
		return true;
	/* <major>_<minor> */
	return rest[0] >= '1' && rest[0] <= '5' && rest[1] == '_' && rest[2] >= '0' && rest[2] <= '9' && rest[3] == 0;
}

typedef enum { PK_BOOL, PK_NUMBER, PK_STRING, PK_ARRAY, PK_DICT, PK_DATA, PK_PROFILE } PropKind;

static const struct { const char *key; PropKind kind; } supportedProps[] = {
	{ "RealTime", PK_BOOL },
	{ "AllowFrameReordering", PK_BOOL },
	{ "AverageBitRate", PK_NUMBER },
	{ "ConstantBitRate", PK_NUMBER },
	{ "SpatialAdaptiveQPLevel", PK_NUMBER },
	{ "MaxKeyFrameInterval", PK_NUMBER },
	{ "MaxKeyFrameIntervalDuration", PK_NUMBER },
	{ "ExpectedFrameRate", PK_NUMBER },
	{ "DataRateLimits", PK_ARRAY },
	{ "ProfileLevel", PK_PROFILE },
	{ "ColorPrimaries", PK_STRING },
	{ "TransferFunction", PK_STRING },
	{ "YCbCrMatrix", PK_STRING },
	{ "PixelAspectRatio", PK_DICT },
	{ "PixelTransferProperties", PK_DICT },
	{ "MasteringDisplayColorVolume", PK_DATA },
	{ "ContentLightLevelInfo", PK_DATA },
	{ "AllowTemporalCompression", PK_BOOL },
	{ "H264EntropyMode", PK_STRING },
	{ "MaxAllowedFrameQP", PK_NUMBER },
	{ "MinAllowedFrameQP", PK_NUMBER },
	{ "VBVMaxBitRate", PK_NUMBER },
	{ "VBVBufferDuration", PK_NUMBER },
};

static int find_prop(CFStringRef key)
{
	char buf[64];
	if (!CFStringGetCString(key, buf, sizeof(buf), kCFStringEncodingUTF8))
		return -1;
	for (size_t i = 0; i < sizeof(supportedProps) / sizeof(supportedProps[0]); i++)
		if (!strcmp(buf, supportedProps[i].key))
			return (int)i;
	return -1;
}

static bool is_session(VTSessionRef s)
{
	return s != NULL && CFGetTypeID(s) == VTCompressionSessionGetTypeID();
}

OSStatus VTCompressionSessionSetPropertyInternal(VTSessionRef sessionRef, CFStringRef key, CFTypeRef value)
{
	VTCS s = (VTCS)sessionRef;
	if (!is_session(sessionRef) || key == NULL)
		return kVTParameterErr;
	pthread_mutex_lock(&s->lock);
	if (s->invalidated) {
		pthread_mutex_unlock(&s->lock);
		return kVTInvalidSessionErr;
	}
	OSStatus st = noErr;
	if (CFEqual(key, kVTCompressionPropertyKey_EncoderID)) {
		st = kVTPropertyReadOnlyErr;
	} else {
		int idx = find_prop(key);
		if (idx < 0) {
			st = kVTPropertyNotSupportedErr;
		} else {
			CFTypeID t = value ? CFGetTypeID(value) : 0;
			bool ok = false;
			switch (supportedProps[idx].kind) {
			case PK_BOOL: ok = t == CFBooleanGetTypeID(); break;
			case PK_NUMBER: ok = t == CFNumberGetTypeID(); break;
			case PK_STRING: ok = t == CFStringGetTypeID(); break;
			case PK_ARRAY: ok = t == CFArrayGetTypeID(); break;
			case PK_DICT: ok = t == CFDictionaryGetTypeID(); break;
			case PK_DATA: ok = t == CFDataGetTypeID(); break;
			case PK_PROFILE: ok = t == CFStringGetTypeID() && profile_level_valid(s->codecType, value); break;
			}
			if (value == NULL || ok) {
				CFTypeRef old = CFDictionaryGetValue(s->props, key);
				bool changed = old == NULL || value == NULL ? old != value : !CFEqual(old, value);
				if (value == NULL)
					CFDictionaryRemoveValue(s->props, key);
				else
					CFDictionarySetValue(s->props, key, value);
				if (changed && (CFEqual(key, kVTCompressionPropertyKey_AverageBitRate) ||
					CFEqual(key, kVTCompressionPropertyKey_ExpectedFrameRate)))
					s->rateDirty = true;
				else if (changed && !CFEqual(key, kVTCompressionPropertyKey_DataRateLimits)) /* has no effect yet */
					s->propsDirty = true;
			} else {
				st = kVTParameterErr;
			}
		}
	}
	pthread_mutex_unlock(&s->lock);
	return st;
}

OSStatus VTCompressionSessionSetPropertiesInternal(VTSessionRef session, CFDictionaryRef dict)
{
	if (!is_session(session) || dict == NULL)
		return kVTParameterErr;
	CFIndex n = CFDictionaryGetCount(dict);
	const void **keys = malloc((n ? n : 1) * sizeof(void *));
	const void **vals = malloc((n ? n : 1) * sizeof(void *));
	if (keys == NULL || vals == NULL) {
		free(keys); free(vals);
		return kVTAllocationFailedErr;
	}
	CFDictionaryGetKeysAndValues(dict, keys, vals);
	OSStatus first = noErr;
	for (CFIndex i = 0; i < n; i++) {
		OSStatus st = VTCompressionSessionSetPropertyInternal(session, keys[i], vals[i]);
		if (st != noErr && first == noErr)
			first = st;
	}
	free(keys); free(vals);
	return first;
}

OSStatus VTCompressionSessionCopyPropertyInternal(VTSessionRef sessionRef, CFStringRef key, CFAllocatorRef allocator, void *out)
{
	VTCS s = (VTCS)sessionRef;
	CFTypeRef *res = (CFTypeRef *)out;
	*res = NULL;
	if (!is_session(sessionRef) || key == NULL)
		return kVTParameterErr;
	pthread_mutex_lock(&s->lock);
	if (s->invalidated) {
		pthread_mutex_unlock(&s->lock);
		return kVTInvalidSessionErr;
	}
	OSStatus st = noErr;
	if (CFEqual(key, kVTCompressionPropertyKey_EncoderID)) {
		*res = CFRetain(encoder_id_for(s->codecType, s->hardware));
	} else if (CFEqual(key, kVTCompressionPropertyKey_UsingHardwareAcceleratedVideoEncoder)) {
		*res = CFRetain(s->hardware ? kCFBooleanTrue : kCFBooleanFalse);
	} else {
		int idx = find_prop(key);
		if (idx < 0) {
			st = kVTPropertyNotSupportedErr;
		} else {
			CFTypeRef v = CFDictionaryGetValue(s->props, key);
			if (v != NULL) {
				*res = CFRetain(v);
			} else if (supportedProps[idx].kind == PK_BOOL && !strcmp(supportedProps[idx].key, "AllowFrameReordering")) {
				*res = CFRetain(kCFBooleanTrue);
			} else if (!strcmp(supportedProps[idx].key, "ExpectedFrameRate")) {
				double d = 30.0;
				*res = CFNumberCreate(allocator, kCFNumberFloat64Type, &d);
			} else if (!strcmp(supportedProps[idx].key, "AverageBitRate") || !strcmp(supportedProps[idx].key, "MaxKeyFrameInterval")) {
				int64_t z = 0;
				*res = CFNumberCreate(allocator, kCFNumberSInt64Type, &z);
			}
		}
	}
	pthread_mutex_unlock(&s->lock);
	return st;
}

/* What a session of this codec type takes, as VTSessionCopySupportedPropertyDictionary describes it. */
static CFDictionaryRef copy_supported_properties(CMVideoCodecType codecType)
{
	CFMutableDictionaryRef d = CFDictionaryCreateMutable(kCFAllocatorDefault, 0,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	if (d == NULL)
		return NULL;
	for (size_t i = 0; i < sizeof(supportedProps) / sizeof(supportedProps[0]); i++) {
		CFMutableDictionaryRef e = CFDictionaryCreateMutable(kCFAllocatorDefault, 0,
			&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
		if (supportedProps[i].kind == PK_PROFILE) {
			static const char *const h264[] = { "Baseline", "Main", "High" };
			static const char *const levels[] = { "3_0", "3_1", "3_2", "4_0", "4_1", "4_2", "5_0", "5_1", "5_2" };
			CFMutableArrayRef list = CFArrayCreateMutable(kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
			if (codecType == kCMVideoCodecType_HEVC) {
				CFArrayAppendValue(list, CFSTR("HEVC_Main_AutoLevel"));
				CFArrayAppendValue(list, CFSTR("HEVC_Main10_AutoLevel"));
			} else {
				for (int p = 0; p < 3; p++) {
					CFStringRef n = CFStringCreateWithFormat(NULL, NULL, CFSTR("H264_%s_AutoLevel"), h264[p]);
					CFArrayAppendValue(list, n); CFRelease(n);
					for (size_t l = 0; l < sizeof(levels) / sizeof(levels[0]); l++) {
						n = CFStringCreateWithFormat(NULL, NULL, CFSTR("H264_%s_%s"), h264[p], levels[l]);
						CFArrayAppendValue(list, n); CFRelease(n);
					}
				}
			}
			CFDictionarySetValue(e, kVTPropertySupportedValueListKey, list);
			CFRelease(list);
		}
		CFStringRef k = CFStringCreateWithCString(NULL, supportedProps[i].key, kCFStringEncodingUTF8);
		CFDictionarySetValue(d, k, e);
		CFRelease(k);
		CFRelease(e);
	}
	CFDictionaryRef readOnly = CFDictionaryCreate(NULL, NULL, NULL, 0, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	CFDictionarySetValue(d, kVTCompressionPropertyKey_EncoderID, readOnly);
	CFRelease(readOnly);
	return d;
}

OSStatus VTCompressionSessionCopySupportedPropertyDictionaryInternal(VTSessionRef sessionRef, CFDictionaryRef *out)
{
	*out = NULL;
	if (!is_session(sessionRef))
		return kVTParameterErr;
	*out = copy_supported_properties(((VTCS)sessionRef)->codecType);
	return *out != NULL ? noErr : kVTAllocationFailedErr;
}

OSStatus VTCopySupportedPropertyDictionaryForEncoder(int32_t width, int32_t height, CMVideoCodecType codecType,
	CFDictionaryRef encoderSpecification, CFStringRef *encoderIDOut, CFDictionaryRef *supportedPropertiesOut)
{
	/* The outputs are written only on success, as macOS 26.7.3 leaves them on an error. */
	/* GUESS: the sizes that VTCompressionSessionCreate refuses are refused with the same status. */
	if (width <= 0 || height <= 0)
		return kVTParameterErr;

	EncoderChoice choice;
	OSStatus st = select_encoder(codecType, encoderSpecification, &choice);
	if (st != noErr)
		return st;
	if (supportedPropertiesOut != NULL) {
		CFDictionaryRef properties = copy_supported_properties(codecType);
		if (properties == NULL)
			return kVTAllocationFailedErr;
		*supportedPropertiesOut = properties;
	}
	if (encoderIDOut != NULL)
		*encoderIDOut = CFRetain(encoder_id_for(codecType, choice.hardware));
	return noErr;
}

#pragma mark - Session object

static void free_item(EncItem *it)
{
	if (it->pixelBuffer) CFRelease(it->pixelBuffer);
	if (it->handler) Block_release(it->handler);
	free(it);
}

static void close_encoder(VTCS s)
{
	if (s->avctx) avcodec_free_context(&s->avctx);
	if (s->frame) av_frame_free(&s->frame);
	if (s->packet) av_packet_free(&s->packet);
	if (s->transfer) {
		VTPixelTransferSessionInvalidate(s->transfer);
		CFRelease(s->transfer);
		s->transfer = NULL;
	}
	if (s->transferProperties) {
		CFRelease(s->transferProperties);
		s->transferProperties = NULL;
	}
	CVPixelBufferRelease(s->transferred);
	s->transferred = NULL;
	EncItem *it = s->pendHead;
	while (it) { EncItem *n = it->next; free_item(it); it = n; }
	s->pendHead = s->pendTail = NULL;
}

static void VTCompressionSessionFinalize(CFTypeRef cf)
{
	VTCS s = (VTCS)cf;
	if (s->queue)
		dispatch_release(s->queue);
	if (s->slots)
		dispatch_release(s->slots);
	close_encoder(s);
	if (s->formatDesc) CFRelease(s->formatDesc);
	if (s->pool) CVPixelBufferPoolRelease(s->pool);
	if (s->props) CFRelease(s->props);
	if (s->dataAllocator) CFRelease(s->dataAllocator);
	pthread_mutex_destroy(&s->lock);
}

static const CFRuntimeClass VTCompressionSessionClass = {
	.version = 0,
	.className = "VTCompressionSession",
	.finalize = VTCompressionSessionFinalize,
};

CFTypeID VTCompressionSessionGetTypeID(void)
{
	static CFTypeID id;
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		id = _CFRuntimeRegisterClass(&VTCompressionSessionClass);
	});
	return id;
}

static OSType pick_source_format(CFDictionaryRef attrs)
{
	OSType fmt = kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange;
	if (attrs == NULL)
		return fmt;
	CFTypeRef v = CFDictionaryGetValue(attrs, kCVPixelBufferPixelFormatTypeKey);
	if (v != NULL && CFGetTypeID(v) == CFArrayGetTypeID() && CFArrayGetCount(v) > 0)
		v = CFArrayGetValueAtIndex(v, 0);
	int32_t n = 0;
	if (v != NULL && CFGetTypeID(v) == CFNumberGetTypeID() && CFNumberGetValue(v, kCFNumberSInt32Type, &n))
		fmt = (OSType)n;
	return fmt;
}

/* The buffers have the size that the attributes ask for: the encoder scales the images to the size of the session. */
static CVPixelBufferPoolRef make_pool(int32_t w, int32_t h, OSType fmt, CFDictionaryRef srcAttrs)
{
	CFMutableDictionaryRef a = srcAttrs ? CFDictionaryCreateMutableCopy(NULL, 0, srcAttrs)
		: CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	int32_t zero = 0;
	CFNumberRef nw = CFNumberCreate(NULL, kCFNumberSInt32Type, &w);
	CFNumberRef nh = CFNumberCreate(NULL, kCFNumberSInt32Type, &h);
	CFNumberRef nf = CFNumberCreate(NULL, kCFNumberSInt32Type, &fmt);
	CFNumberRef nz = CFNumberCreate(NULL, kCFNumberSInt32Type, &zero);
	CFDictionaryAddValue(a, kCVPixelBufferWidthKey, nw);
	CFDictionaryAddValue(a, kCVPixelBufferHeightKey, nh);
	CFDictionarySetValue(a, kCVPixelBufferPixelFormatTypeKey, nf);
	if (srcAttrs == NULL) {
		CFDictionarySetValue(a, CFSTR("ExtendedPixelsRight"), nz);
		CFDictionarySetValue(a, CFSTR("ExtendedPixelsBottom"), nz);
	}
	if (CFDictionaryGetValue(a, kCVPixelBufferIOSurfacePropertiesKey) == NULL) {
		CFMutableDictionaryRef io = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
		CFDictionarySetValue(io, CFSTR("IOSurfacePurgeWhenNotInUse"), kCFBooleanTrue);
		CFDictionarySetValue(a, kCVPixelBufferIOSurfacePropertiesKey, io);
		CFRelease(io);
	}
	CFRelease(nw); CFRelease(nh); CFRelease(nf); CFRelease(nz);
	CVPixelBufferPoolRef pool = NULL;
	if (CVPixelBufferPoolCreate(kCFAllocatorDefault, NULL, a, &pool) != kCVReturnSuccess)
		pool = NULL;
	CFRelease(a);
	return pool;
}

OSStatus VTCompressionSessionCreate(CFAllocatorRef allocator, int32_t width, int32_t height, CMVideoCodecType codecType,
	CFDictionaryRef encoderSpecification, CFDictionaryRef sourceImageBufferAttributes,
	CFAllocatorRef compressedDataAllocator, VTCompressionOutputCallback outputCallback, void *outputCallbackRefCon,
	VTCompressionSessionRef *compressionSessionOut)
{
	if (compressionSessionOut == NULL)
		return kVTParameterErr;
	*compressionSessionOut = NULL;
	if (width <= 0 || height <= 0)
		return kVTParameterErr;

	EncoderChoice choice;
	OSStatus st = select_encoder(codecType, encoderSpecification, &choice);
	if (st == noErr)
		st = select_encoder_for_size(codecType, width, height, &choice);
	if (st != noErr)
		return st;

	VTCS s = (VTCS)_CFRuntimeCreateInstance(allocator, VTCompressionSessionGetTypeID(),
		sizeof(struct OpaqueVTCompressionSession) - sizeof(CFRuntimeBase), NULL);
	if (s == NULL)
		return kVTAllocationFailedErr;
	memset((char *)s + sizeof(CFRuntimeBase), 0, sizeof(struct OpaqueVTCompressionSession) - sizeof(CFRuntimeBase));

	s->width = width;
	s->height = height;
	s->codecType = codecType;
	s->codecId = codec_id_for(codecType);
	s->codec = choice.codec;
	s->hardware = choice.hardware;
	s->hardwareRequired = choice.hardwareRequired;
	spec_bool(encoderSpecification, kVTVideoEncoderSpecification_EnableLowLatencyRateControl, &s->lowLatency);
	s->pixFmt = choice.pixFmt;
	s->callback = outputCallback;
	s->callbackRefCon = outputCallbackRefCon;
	if (compressedDataAllocator != NULL)
		s->dataAllocator = CFRetain(compressedDataAllocator);
	s->sourceFormat = pick_source_format(sourceImageBufferAttributes);
	s->fullRange = VTPixelTransferFormatRange(s->sourceFormat) == AVCOL_RANGE_JPEG;
	s->props = CFDictionaryCreateMutable(kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	pthread_mutex_init(&s->lock, NULL);
	s->queue = dispatch_queue_create("org.darlinghq.videotoolbox.encode", DISPATCH_QUEUE_SERIAL);
	s->slots = dispatch_semaphore_create(MAX_QUEUED_FRAMES);
	dispatch_queue_set_specific(s->queue, &queueKey, s, NULL);
	s->pool = make_pool(width, height, s->sourceFormat, sourceImageBufferAttributes);

	*compressionSessionOut = s;
	return noErr;
}

CVPixelBufferPoolRef VTCompressionSessionGetPixelBufferPool(VTCompressionSessionRef session)
{
	if (!is_session(session))
		return NULL;
	pthread_mutex_lock(&session->lock);
	CVPixelBufferPoolRef p = session->invalidated ? NULL : session->pool;
	pthread_mutex_unlock(&session->lock);
	return p;
}

#pragma mark - Encoder (queue only)

static bool get_prop_number(VTCS s, const char *key, double *out)
{
	CFStringRef k = CFStringCreateWithCString(NULL, key, kCFStringEncodingUTF8);
	CFTypeRef v = CFDictionaryGetValue(s->props, k);
	CFRelease(k);
	return v != NULL && CFNumberGetValue(v, kCFNumberFloat64Type, out);
}

static bool get_prop_bool(VTCS s, const char *key, bool def)
{
	CFStringRef k = CFStringCreateWithCString(NULL, key, kCFStringEncodingUTF8);
	CFTypeRef v = CFDictionaryGetValue(s->props, k);
	CFRelease(k);
	return v != NULL ? CFBooleanGetValue(v) : def;
}

/*
 * The hardware encoders name their options differently from libx264: key frames on request are IDR frames, and real
 * time encoding leaves out the encoder's look-ahead. NVENC by default gives a frame out only when all its surfaces are
 * in use. A delay of the B-frames and two more makes it hold back one frame more than it reorders, which keeps it busy:
 * with less it is slower, with more it is not faster. Options that an encoder lacks are ignored.
 */
static void set_hardware_options(AVCodecContext *c, bool realtime)
{
	av_opt_set(c->priv_data, "forced_idr", "1", 0);
	av_opt_set_int(c->priv_data, "delay", realtime ? 0 : c->max_b_frames + 2, 0);
	if (realtime)
		av_opt_set(c->priv_data, "zerolatency", "1", 0);
}

static OSStatus open_selected_encoder(VTCS s)
{
	pthread_mutex_lock(&s->lock);
	double fps = 30, bitrate = 0, keyint = 0, keydur = 0;
	get_prop_number(s, "ExpectedFrameRate", &fps);
	get_prop_number(s, "AverageBitRate", &bitrate);
	get_prop_number(s, "MaxKeyFrameInterval", &keyint);
	get_prop_number(s, "MaxKeyFrameIntervalDuration", &keydur);
	/* The low-latency rate control is for live use: a frame comes out before the next one is needed. */
	bool realtime = s->lowLatency || get_prop_bool(s, "RealTime", false);
	bool reorder = get_prop_bool(s, "AllowFrameReordering", true);
	bool temporal = get_prop_bool(s, "AllowTemporalCompression", true);
	double minQP = 0, maxQP = 0, vbvRate = 0, vbvDuration = 0;
	get_prop_number(s, "MinAllowedFrameQP", &minQP);
	get_prop_number(s, "MaxAllowedFrameQP", &maxQP);
	get_prop_number(s, "VBVMaxBitRate", &vbvRate);
	get_prop_number(s, "VBVBufferDuration", &vbvDuration);
	bool cavlc = false;
	CFTypeRef entropy = CFDictionaryGetValue(s->props, CFSTR("H264EntropyMode"));
	if (entropy != NULL && CFGetTypeID(entropy) == CFStringGetTypeID())
		cavlc = CFEqual(entropy, kVTH264EntropyMode_CAVLC);
	char profile[80] = "";
	CFTypeRef pl = CFDictionaryGetValue(s->props, kVTCompressionPropertyKey_ProfileLevel);
	if (pl != NULL)
		CFStringGetCString(pl, profile, sizeof(profile), kCFStringEncodingUTF8);
	CFDictionaryRef transferProperties = CFDictionaryGetValue(s->props, kVTCompressionPropertyKey_PixelTransferProperties);
	CFTypeRef matrix = CFDictionaryGetValue(s->props, kVTCompressionPropertyKey_YCbCrMatrix);
	/* GUESS: a transfer destination matrix also names the encoded matrix. */
	if (!matrix && transferProperties)
		matrix = CFDictionaryGetValue(transferProperties, kVTPixelTransferPropertyKey_DestinationYCbCrMatrix);
	/* QUIRK: without a matrix property, the stream has no named matrix. Black-box observation on macOS 27.3 (tier 2).
	 * Test: test_encode_matrix_range_27. */
	int colorSpace = matrix ? VTPixelTransferColorSpace(matrix) : AVCOL_SPC_UNSPECIFIED;
	if (transferProperties)
		CFRetain(transferProperties);
	s->propsDirty = false;
	s->rateDirty = false;
	pthread_mutex_unlock(&s->lock);

	if (fps < 1 || fps > 1000)
		fps = 30;
	AVCodecContext *c = avcodec_alloc_context3(s->codec);
	if (c == NULL) {
		if (transferProperties)
			CFRelease(transferProperties);
		return kVTAllocationFailedErr;
	}
	c->width = coded_side(s->codec, s->width);
	c->height = coded_side(s->codec, s->height);
	c->pix_fmt = s->pixFmt;
	c->time_base = (AVRational){ 1, (int)(fps + 0.5) };
	c->framerate = (AVRational){ (int)(fps + 0.5), 1 };
	c->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
	c->log_level_offset = 8;
	/* H.264 and HEVC signal the range and matrix in the SPS VUI, set when the encoder opens. */
	c->color_range = s->fullRange ? AVCOL_RANGE_JPEG : AVCOL_RANGE_MPEG;
	c->colorspace = colorSpace;
	if (bitrate > 0)
		c->bit_rate = (int64_t)bitrate;
	int gop = keyint > 0 ? (int)keyint : (keydur > 0 ? (int)(keydur * fps + 0.5) : 250);
	/* Without temporal compression every frame is a key frame. */
	c->gop_size = !temporal ? 1 : (gop < 1 ? 1 : gop);
	c->max_b_frames = (reorder && !realtime && temporal) ? 2 : 0;
	if (minQP >= 1 && minQP <= 51)
		c->qmin = (int)minQP;
	if (maxQP >= 1 && maxQP <= 51 && maxQP >= minQP)
		c->qmax = (int)maxQP;
	if (vbvRate > 0) {
		c->rc_max_rate = (int64_t)vbvRate;
		if (vbvDuration > 0)
			c->rc_buffer_size = (int)(vbvRate * vbvDuration);
	}

	const char *prof = NULL;
	if (strstr(profile, "Baseline")) { prof = "baseline"; c->max_b_frames = 0; }
	else if (strstr(profile, "ConstrainedHigh")) { prof = "high"; c->max_b_frames = 0; }
	else if (strstr(profile, "Main10")) prof = "main10";
	else if (strstr(profile, "Main")) prof = "main";
	else if (strstr(profile, "High")) prof = "high";
	if (s->codecId == AV_CODEC_ID_H264) {
		if (prof) av_opt_set(c->priv_data, "profile", prof, 0);
		/* libx264 takes the profile as a ceiling and signals the lowest one the stream fits: its fastest preset leaves
		 * out CABAC and so makes a Main or High stream a Constrained Baseline one. A requested Main or High profile
		 * keeps the next preset, which keeps the tools of the profile. */
		bool fullProfile = prof != NULL && strcmp(prof, "baseline") != 0;
		av_opt_set(c->priv_data, "preset", realtime ? (fullProfile ? "superfast" : "ultrafast") : "veryfast", 0);
		if (realtime) av_opt_set(c->priv_data, "tune", "zerolatency", 0);
		av_opt_set(c->priv_data, "forced-idr", "1", 0);
		if (s->hardware)
			set_hardware_options(c, realtime);
		if (cavlc)
			av_opt_set(c->priv_data, "coder", "vlc", 0);
		/* Explicit levels: "H264_<profile>_<major>_<minor>" */
		int major, minor;
		const char *lv = strrchr(profile, '_');
		if (lv && lv > profile && lv[-1] >= '0' && lv[-1] <= '9' && sscanf(lv - 2, "%d_%d", &major, &minor) == 2)
			c->level = major * 10 + minor;
	} else {
		av_opt_set(c->priv_data, "preset", realtime ? "ultrafast" : "veryfast", 0);
		if (realtime) av_opt_set(c->priv_data, "tune", "zerolatency", 0);
		av_opt_set(c->priv_data, "forced-idr", "1", 0);
		av_opt_set(c->priv_data, "x265-params", "log-level=error", 0);
		if (s->hardware)
			set_hardware_options(c, realtime);
	}

	if (avcodec_open2(c, s->codec, NULL) < 0) {
		avcodec_free_context(&c);
		if (transferProperties)
			CFRelease(transferProperties);
		return kVTVideoEncoderMalfunctionErr;
	}
	s->avctx = c;
	s->transferProperties = transferProperties;
	s->encoderFrameRate = fps;
	s->formatStale = s->formatDesc != NULL;
	s->frame = av_frame_alloc();
	s->packet = av_packet_alloc();
	if (s->frame == NULL || s->packet == NULL) {
		close_encoder(s);
		return kVTAllocationFailedErr;
	}
	s->frame->format = s->pixFmt;
	s->frame->width = c->width;
	s->frame->height = c->height;
	s->frame->color_range = c->color_range;
	s->frame->colorspace = c->colorspace;
	if (av_frame_get_buffer(s->frame, 0) < 0) {
		close_encoder(s);
		return kVTAllocationFailedErr;
	}
	return noErr;
}

/*
 * Gives a new bit rate or frame rate to the running encoder, so that the stream goes on without a key frame. FFmpeg's
 * encoders read the bit rate again with each frame, while the frame rate is fixed when they are opened: the bit rate for
 * that frame rate stands for both. Returns false if only a new encoder instance can take the change.
 */
static bool update_rate(VTCS s)
{
	pthread_mutex_lock(&s->lock);
	double fps = 30, bitrate = 0, keyint = 0, keydur = 0;
	get_prop_number(s, "ExpectedFrameRate", &fps);
	get_prop_number(s, "AverageBitRate", &bitrate);
	get_prop_number(s, "MaxKeyFrameInterval", &keyint);
	get_prop_number(s, "MaxKeyFrameIntervalDuration", &keydur);
	s->rateDirty = false;
	pthread_mutex_unlock(&s->lock);
	if (fps < 1 || fps > 1000)
		fps = 30;
	bool sameFps = fps == s->encoderFrameRate;
	if (!sameFps && keyint <= 0 && keydur > 0) /* the interval in frames follows from the frame rate */
		return false;
	if (bitrate <= 0 && s->avctx->bit_rate == 0)
		return sameFps;
	if (bitrate <= 0 || s->avctx->bit_rate == 0)
		return false;
	double rate = bitrate * s->encoderFrameRate / fps;
	if (rate < 1000 || rate > INT32_MAX)
		return false;
	s->avctx->bit_rate = (int64_t)rate;
	return true;
}

static OSStatus open_encoder(VTCS s)
{
	OSStatus st = open_selected_encoder(s);
	EncoderChoice software;
	if (st != kVTVideoEncoderMalfunctionErr || !s->hardware || s->hardwareRequired
		|| select_software_encoder(s->codecId, &software) != noErr)
		return st;
	/* The hardware encoder does not take this session, for example because of the size of its pictures. */
	pthread_mutex_lock(&s->lock);
	s->codec = software.codec;
	s->hardware = software.hardware;
	s->pixFmt = software.pixFmt;
	pthread_mutex_unlock(&s->lock);
	return open_selected_encoder(s);
}

static OSStatus make_format_description(VTCS s, const uint8_t *annexb, size_t size)
{
	CFDataRef record = s->codecId == AV_CODEC_ID_HEVC ? build_hvcc(annexb, size) : build_avcc(annexb, size);
	if (record == NULL)
		return kVTVideoEncoderMalfunctionErr;

	CFMutableDictionaryRef ext = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFMutableDictionaryRef atoms = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFDictionarySetValue(atoms, s->codecId == AV_CODEC_ID_HEVC ? CFSTR("hvcC") : CFSTR("avcC"), record);
	CFDictionarySetValue(ext, kCMFormatDescriptionExtension_SampleDescriptionExtensionAtoms, atoms);
	int32_t one = 1, zero = 0, depth = 24, q = 512, eight = 8;
	CFNumberRef n1 = CFNumberCreate(NULL, kCFNumberSInt32Type, &one);
	CFNumberRef n0 = CFNumberCreate(NULL, kCFNumberSInt32Type, &zero);
	CFNumberRef nd = CFNumberCreate(NULL, kCFNumberSInt32Type, &depth);
	CFNumberRef nq = CFNumberCreate(NULL, kCFNumberSInt32Type, &q);
	CFDictionarySetValue(ext, kCMFormatDescriptionExtension_FieldCount, n1);
	CFDictionarySetValue(ext, kCMFormatDescriptionExtension_ChromaLocationBottomField, kCMFormatDescriptionChromaLocation_Left);
	CFDictionarySetValue(ext, kCMFormatDescriptionExtension_ChromaLocationTopField, kCMFormatDescriptionChromaLocation_Left);
	CFDictionarySetValue(ext, kCMFormatDescriptionExtension_Depth, nd);
	CFDictionarySetValue(ext, kCMFormatDescriptionExtension_FormatName, s->codecId == AV_CODEC_ID_HEVC ? CFSTR("HEVC") : CFSTR("H.264"));
	CFStringRef matrix = VTPixelTransferMatrixForColorSpace(s->frame->colorspace);
	if (matrix)
		CFDictionarySetValue(ext, kCVImageBufferYCbCrMatrixKey, matrix);
	/* QUIRK: video range is absent without a matrix property. Black-box observation on macOS 27.3 (tier 2).
	 * Test: test_encode_matrix_range_27. */
	if (s->fullRange || matrix)
		CFDictionarySetValue(ext, kCMFormatDescriptionExtension_FullRangeVideo, s->fullRange ? kCFBooleanTrue : kCFBooleanFalse);
	CFDictionarySetValue(ext, kCMFormatDescriptionExtension_RevisionLevel, n0);
	CFDictionarySetValue(ext, kCMFormatDescriptionExtension_SpatialQuality, nq);
	CFDictionarySetValue(ext, kCMFormatDescriptionExtension_TemporalQuality, nq);
	CFDictionarySetValue(ext, kCMFormatDescriptionExtension_Version, n0);
	if (s->codecId == AV_CODEC_ID_HEVC) {
		CFNumberRef n8 = CFNumberCreate(NULL, kCFNumberSInt32Type, &eight);
		CFDictionarySetValue(ext, CFSTR("BitsPerComponent"), n8);
		CFRelease(n8);
	} else {
		int32_t one32 = 1;
		CFNumberRef sp = CFNumberCreate(NULL, kCFNumberSInt32Type, &one32);
		const void *k[] = { CFSTR("HorizontalSpacing"), CFSTR("VerticalSpacing") };
		const void *v[] = { sp, sp };
		CFDictionaryRef par = CFDictionaryCreate(NULL, k, v, 2, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
		CFDictionarySetValue(ext, kCMFormatDescriptionExtension_PixelAspectRatio, par);
		CFRelease(par);
		CFRelease(sp);
	}
	CMVideoFormatDescriptionRef fd = NULL;
	OSStatus st = CMVideoFormatDescriptionCreate(NULL, s->codecType, s->width, s->height, ext, &fd);
	CFRelease(n1); CFRelease(n0); CFRelease(nd); CFRelease(nq);
	CFRelease(atoms); CFRelease(ext); CFRelease(record);
	if (st != noErr)
		return kVTAllocationFailedErr;
	s->formatStale = false;
	/* A stream that goes on with the same parameter sets keeps its description. */
	if (s->formatDesc && CMFormatDescriptionEqual(s->formatDesc, fd)) {
		CFRelease(fd);
		return noErr;
	}
	if (s->formatDesc) CFRelease(s->formatDesc);
	s->formatDesc = fd;
	return noErr;
}

static void deliver(VTCS s, EncItem *it, OSStatus status, CMSampleBufferRef sb)
{
	VTEncodeInfoFlags flags = 0;
	if (it && it->handler)
		it->handler(status, flags, sb);
	else if (s->callback)
		s->callback(s->callbackRefCon, it ? it->refcon : NULL, status, flags, sb);
}

static EncItem *take_pending(VTCS s, int64_t seq)
{
	EncItem *prev = NULL;
	for (EncItem *it = s->pendHead; it; prev = it, it = it->next) {
		if (it->seq == seq) {
			if (prev) prev->next = it->next; else s->pendHead = it->next;
			if (s->pendTail == it) s->pendTail = prev;
			it->next = NULL;
			return it;
		}
	}
	return NULL;
}

/*
 * The encoder numbers the frames in presentation order (the sequence numbers of encode_item) and returns the decode
 * order number of each packet in pkt->dts, which runs behind the frame numbers by the reorder delay and starts
 * negative. The decode time of the packet is the presentation time of the frame with that number, extrapolated
 * before the first frame, so it never exceeds the packet's own presentation time.
 */
static CMTime decode_time(VTCS s, int64_t number, CMTime pts)
{
	if (number == AV_NOPTS_VALUE || number >= s->nextSeq)
		return pts;
	int64_t base = s->encoderBaseSeq;
	if (number >= base)
		return s->nextSeq - number <= PTS_RING ? s->ptsRing[number % PTS_RING] : pts;
	if (s->nextSeq - base < 2 || s->nextSeq - (base + 1) > PTS_RING)
		return pts;
	CMTime first = s->ptsRing[base % PTS_RING];
	CMTime step = CMTimeSubtract(s->ptsRing[(base + 1) % PTS_RING], first);
	return CMTimeAdd(first, CMTimeMultiply(step, (int32_t)(number - base)));
}

static void emit_packet(VTCS s, AVPacket *pkt)
{
	EncItem *it = take_pending(s, pkt->pts);
	if (it == NULL)
		return;

	OSStatus st = noErr;
	if (s->formatDesc == NULL || s->formatStale) {
		const uint8_t *hdr = s->avctx->extradata;
		size_t hl = s->avctx->extradata_size;
		st = hdr ? make_format_description(s, hdr, hl) : kVTVideoEncoderMalfunctionErr;
		if (st != noErr)
			st = make_format_description(s, pkt->data, pkt->size);
	}
	CMTime dts = decode_time(s, pkt->dts, it->pts);
	bool key = (pkt->flags & AV_PKT_FLAG_KEY) != 0;
	CMSampleBufferRef sb = NULL;
	if (st == noErr) {
		size_t sz = 0;
		uint8_t *data = annexb_to_avcc(pkt->data, pkt->size, &sz);
		CMBlockBufferRef bb = NULL;
		if (data == NULL) {
			st = kVTAllocationFailedErr;
		} else {
			CFAllocatorRef alloc = s->dataAllocator ? s->dataAllocator : kCFAllocatorDefault;
			void *mem = CFAllocatorAllocate(alloc, sz, 0);
			if (mem == NULL) {
				st = kVTAllocationFailedErr;
			} else {
				memcpy(mem, data, sz);
				/* The block buffer owns the memory and frees it through the same allocator. */
				st = CMBlockBufferCreateWithMemoryBlock(kCFAllocatorDefault, mem, sz, alloc, NULL, 0, sz, 0, &bb);
				if (st != noErr)
					CFAllocatorDeallocate(alloc, mem);
			}
			if (st == noErr) {
				CMSampleTimingInfo timing = { it->duration, it->pts, dts };
				st = CMSampleBufferCreate(kCFAllocatorDefault, bb, true, NULL, NULL, s->formatDesc, 1, 1, &timing, 1, &sz, &sb);
			}
			if (bb) CFRelease(bb);
			free(data);
		}
	}
	if (st == noErr && sb != NULL) {
		CFArrayRef arr = CMSampleBufferGetSampleAttachmentsArray(sb, true);
		CFMutableDictionaryRef a = arr && CFArrayGetCount(arr) ? (CFMutableDictionaryRef)CFArrayGetValueAtIndex(arr, 0) : NULL;
		if (a) {
			bool nonRef = s->codecId == AV_CODEC_ID_H264 && pkt->size > 4;
			if (nonRef) {
				/* NAL header of the first unit after its start code: nal_ref_idc == 0 means nothing refers to it. */
				const uint8_t *p = pkt->data;
				size_t i = 0;
				while (i + 3 < (size_t)pkt->size && !(p[i] == 0 && p[i + 1] == 0 && p[i + 2] == 1)) i++;
				nonRef = i + 3 < (size_t)pkt->size && ((p[i + 3] >> 5) & 3) == 0 && (p[i + 3] & 0x1f) == 1;
			}
			CFDictionarySetValue(a, kCMSampleAttachmentKey_DependsOnOthers, key ? kCFBooleanFalse : kCFBooleanTrue);
			CFDictionarySetValue(a, kCMSampleAttachmentKey_EarlierDisplayTimesAllowed, CMTimeCompare(it->pts, dts) > 0 ? kCFBooleanTrue : kCFBooleanFalse);
			if (!key)
				CFDictionarySetValue(a, kCMSampleAttachmentKey_NotSync, kCFBooleanTrue);
			else if (s->codecId == AV_CODEC_ID_HEVC)
				CFDictionarySetValue(a, kCMSampleAttachmentKey_NotSync, kCFBooleanFalse);
			if (nonRef && CMTimeCompare(it->pts, dts) < 0)
				CFDictionarySetValue(a, kCMSampleAttachmentKey_IsDependedOnByOthers, kCFBooleanFalse);
		}
	}
	pthread_mutex_lock(&s->lock);
	bool inv = s->invalidated;
	pthread_mutex_unlock(&s->lock);
	if (!inv)
		deliver(s, it, st, st == noErr ? sb : NULL);
	if (sb) CFRelease(sb);
	free_item(it);
}

static void receive_all(VTCS s)
{
	for (;;) {
		int r = avcodec_receive_packet(s->avctx, s->packet);
		if (r < 0)
			break;
		emit_packet(s, s->packet);
		av_packet_unref(s->packet);
	}
}

static void fail_pending(VTCS s, OSStatus st)
{
	EncItem *it = s->pendHead;
	s->pendHead = s->pendTail = NULL;
	while (it) {
		EncItem *n = it->next;
		deliver(s, it, st, NULL);
		free_item(it);
		it = n;
	}
}

static OSStatus transfer_image(VTCS s, CVPixelBufferRef source, CVPixelBufferRef *out)
{
	OSType type = CVPixelBufferGetPixelFormatType(source);
	CFStringRef matrix = VTPixelTransferMatrixForColorSpace(s->frame->colorspace);
	CFDictionaryRef properties = s->transferProperties;
	CFIndex propertyCount = properties ? CFDictionaryGetCount(properties) : 0;
	CFTypeRef mode = properties ? CFDictionaryGetValue(properties, kVTPixelTransferPropertyKey_ScalingMode) : NULL;
	bool nv12 = s->pixFmt == AV_PIX_FMT_NV12;
	OSType biPlanar = s->fullRange ? kCVPixelFormatType_420YpCbCr8BiPlanarFullRange : kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange;
	OSType planar = s->fullRange ? kCVPixelFormatType_420YpCbCr8PlanarFullRange : kCVPixelFormatType_420YpCbCr8Planar;

	/* QUIRK: YCbCr keeps its sample values when no matrix property is set, even if tags change.
	 * An untagged input also keeps them when naming a matrix. Black-box observation on macOS 27.3 (tier 2).
	 * Test: test_encode_matrix_range_27. */
	CFTypeRef tag = matrix ? CVBufferGetAttachment(source, kCVImageBufferYCbCrMatrixKey, NULL) : NULL;
	if ((type == planar || type == biPlanar) &&
		CVPixelBufferGetWidth(source) == (size_t)s->width && CVPixelBufferGetHeight(source) == (size_t)s->height &&
		(!tag || VTPixelTransferColorSpace(tag) == s->frame->colorspace) &&
		(propertyCount == 0 || (propertyCount == 1 && mode && CFEqual(mode, kVTScalingMode_Normal)))) {
		*out = source;
		return noErr;
	}

	if (s->transfer == NULL) {
		OSStatus status = VTPixelTransferSessionCreate(NULL, &s->transfer);
		if (status != noErr)
			return status;
		if (properties)
			VTPixelTransferSessionSetPropertiesInternal(s->transfer, properties);
	}
	/* QUIRK: RGB uses BT.709 without a matrix property. Black-box observation on macOS 27.3 (tier 2).
	 * Test: test_encode_matrix_range_27. */
	if (!matrix && VTPixelTransferFormatRange(type) == AVCOL_RANGE_UNSPECIFIED)
		matrix = kCVImageBufferYCbCrMatrix_ITU_R_709_2;
	VTPixelTransferSessionSetPropertyInternal(s->transfer, kVTPixelTransferPropertyKey_DestinationYCbCrMatrix, matrix);
	if (s->transferred == NULL &&
		CVPixelBufferCreate(NULL, s->width, s->height, nv12 ? biPlanar : planar, NULL, &s->transferred) != kCVReturnSuccess)
		return kVTAllocationFailedErr;

	// Attachments carried from the previous source must not become inputs to this frame.
	CVBufferRemoveAllAttachments(s->transferred);
	OSStatus status = VTPixelTransferSessionTransferImage(s->transfer, source, s->transferred);
	if (status == noErr)
		*out = s->transferred;
	return status;
}

// Copies rows at the display size, repeating the last sample into codec alignment padding.
static void copy_frame_plane(const uint8_t *input, size_t inStride, uint8_t *output, size_t outStride,
	int width, int height, int codedWidth, int codedHeight, int bytes)
{
	size_t active = (size_t)width * bytes;
	if (width == codedWidth && height == codedHeight && inStride == active && outStride == active) {
		memcpy(output, input, active * height);
		return;
	}
	for (int y = 0; y < height; y++) {
		uint8_t *dst = output + (size_t)y * outStride;
		const uint8_t *src = input + (size_t)y * inStride;
		memcpy(dst, src, active);
		for (int x = width; x < codedWidth; x++)
			memcpy(dst + x * bytes, src + (width - 1) * bytes, bytes);
	}
	for (int y = height; y < codedHeight; y++)
		memcpy(output + (size_t)y * outStride, output + (size_t)(height - 1) * outStride, (size_t)codedWidth * bytes);
}

static OSStatus fill_frame(VTCS s, CVPixelBufferRef source)
{
	CVPixelBufferRef pb = NULL;
	OSStatus status = transfer_image(s, source, &pb);
	if (status != noErr)
		return status;
	AVFrame *frame = s->frame;
	if (av_frame_make_writable(frame) < 0)
		return kVTAllocationFailedErr;
	if (CVPixelBufferLockBaseAddress(pb, kCVPixelBufferLock_ReadOnly) != kCVReturnSuccess)
		return kVTPixelTransferNotSupportedErr;

	const uint8_t *planes[3];
	size_t strides[3], count = CVPixelBufferGetPlaneCount(pb);
	bool nv12 = s->pixFmt == AV_PIX_FMT_NV12;
	int width = (s->width + 1) / 2, height = (s->height + 1) / 2;
	int codedWidth = (frame->width + 1) / 2, codedHeight = (frame->height + 1) / 2;
	// The layout goes by the format, not by what the buffer has: a 3-plane buffer of a bi-planar format, or the
	// reverse, would be read as the other one.
	OSType type = CVPixelBufferGetPixelFormatType(pb);
	bool threePlanes = type == kCVPixelFormatType_420YpCbCr8Planar || type == kCVPixelFormatType_420YpCbCr8PlanarFullRange;
	if (count != (threePlanes ? 3 : 2))
		goto unsupported;
	for (size_t i = 0; i < count; i++) {
		planes[i] = CVPixelBufferGetBaseAddressOfPlane(pb, i);
		strides[i] = CVPixelBufferGetBytesPerRowOfPlane(pb, i);
		size_t bytes = i == 0 ? s->width : count == 2 ? 2 * width : width;
		size_t rows = i == 0 ? s->height : height;
		if (!planes[i] || strides[i] < bytes || rows > SIZE_MAX / strides[i] || rows > CVPixelBufferGetHeightOfPlane(pb, i) ||
			CVPixelBufferGetWidthOfPlane(pb, i) < (i == 0 ? (size_t)s->width : (size_t)width))
			goto unsupported;
	}

	copy_frame_plane(planes[0], strides[0], frame->data[0], frame->linesize[0],
		s->width, s->height, frame->width, frame->height, 1);
	if (nv12 == (count == 2)) {
		for (size_t i = 1; i < count; i++)
			copy_frame_plane(planes[i], strides[i], frame->data[i], frame->linesize[i],
				width, height, codedWidth, codedHeight, nv12 ? 2 : 1);
	} else {
		// At the display size only the layout of Cb and Cr differs.
		for (int y = 0; y < height; y++) {
			uint8_t *u = frame->data[1] + (size_t)y * frame->linesize[1];
			uint8_t *v = nv12 ? u + 1 : frame->data[2] + (size_t)y * frame->linesize[2];
			const uint8_t *su = planes[1] + (size_t)y * strides[1];
			if (nv12) {
				const uint8_t *sv = planes[2] + (size_t)y * strides[2];
				for (int x = 0; x < width; x++) {
					u[2 * x] = su[x];
					v[2 * x] = sv[x];
				}
			} else {
				for (int x = 0; x < width; x++) {
					u[x] = su[2 * x];
					v[x] = su[2 * x + 1];
				}
			}
			int step = nv12 ? 2 : 1;
			for (int x = width; x < codedWidth; x++) {
				u[step * x] = u[step * (width - 1)];
				v[step * x] = v[step * (width - 1)];
			}
		}
		for (int i = 1; i < (nv12 ? 2 : 3); i++) {
			uint8_t *last = frame->data[i] + (size_t)(height - 1) * frame->linesize[i];
			for (int y = height; y < codedHeight; y++)
				memcpy(frame->data[i] + (size_t)y * frame->linesize[i], last, (size_t)codedWidth * (nv12 ? 2 : 1));
		}
	}
	CVPixelBufferUnlockBaseAddress(pb, kCVPixelBufferLock_ReadOnly);
	return noErr;

unsupported:
	CVPixelBufferUnlockBaseAddress(pb, kCVPixelBufferLock_ReadOnly);
	return kVTPixelTransferNotSupportedErr;
}

/* QUIRK: the first YCbCr format selects the stream range. RGB uses the source attributes.
 * Black-box observation on macOS 27.3 (tier 2). Test: test_encode_matrix_range_27. */
static bool select_encoder_range(VTCS s, CVPixelBufferRef source)
{
	/* GUESS: convert later images to the stream's initial range. */
	if (s->rangeSelected)
		return false;
	s->rangeSelected = true;
	int range = VTPixelTransferFormatRange(CVPixelBufferGetPixelFormatType(source));
	bool fullRange = range == AVCOL_RANGE_UNSPECIFIED ? s->fullRange : range == AVCOL_RANGE_JPEG;
	bool changed = fullRange != s->fullRange;
	s->fullRange = fullRange;
	return changed;
}

static void encode_item(VTCS s, EncItem *it)
{
	pthread_mutex_lock(&s->lock);
	bool inv = s->invalidated;
	bool dirty = s->propsDirty;
	bool rateDirty = s->rateDirty;
	pthread_mutex_unlock(&s->lock);
	if (inv) {
		free_item(it);
		return;
	}
	if (!VTPixelTransferFormatSupported(CVPixelBufferGetPixelFormatType(it->pixelBuffer))) {
		deliver(s, it, kVTPixelTransferNotSupportedErr, NULL);
		free_item(it);
		return;
	}
	// PrepareToEncodeFrames may have opened a codec before the input range was known.
	if (select_encoder_range(s, it->pixelBuffer))
		dirty = true;
	if (s->avctx != NULL && !dirty && rateDirty)
		dirty = !update_rate(s);
	if (s->avctx != NULL && dirty) {
		/* Changed properties apply to a new encoder instance: finish the frames of the old one first. */
		avcodec_send_frame(s->avctx, NULL);
		receive_all(s);
		fail_pending(s, kVTVideoEncoderMalfunctionErr);
		close_encoder(s);
	}
	OSStatus st = noErr;
	if (s->avctx == NULL) {
		st = open_encoder(s);
		s->encoderBaseSeq = s->nextSeq;
	}
	if (st == noErr)
		st = fill_frame(s, it->pixelBuffer);
	if (st == noErr) {
		it->seq = s->nextSeq++;
		s->frame->pts = it->seq;
#if LIBAVUTIL_VERSION_MAJOR >= 58
		s->frame->duration = 1;
#else
		s->frame->pkt_duration = 1;
#endif
		s->frame->pict_type = it->forceKey ? AV_PICTURE_TYPE_I : AV_PICTURE_TYPE_NONE;
		if (avcodec_send_frame(s->avctx, s->frame) < 0) {
			st = kVTVideoEncoderMalfunctionErr;
		} else {
			s->ptsRing[it->seq % PTS_RING] = it->pts;
			CVPixelBufferRelease(it->pixelBuffer);
			it->pixelBuffer = NULL;
			it->next = NULL;
			if (s->pendTail) s->pendTail->next = it; else s->pendHead = it;
			s->pendTail = it;
			receive_all(s);
			return;
		}
	}
	deliver(s, it, st, NULL);
	free_item(it);
}

static void complete_all(VTCS s)
{
	/* With no frame held back there is nothing to drain, and the stream goes on with the frames that follow. */
	if (s->avctx == NULL || s->pendHead == NULL)
		return;
	avcodec_send_frame(s->avctx, NULL);
	receive_all(s);
	fail_pending(s, kVTVideoEncoderMalfunctionErr);
	/* libx264 says that it can be flushed, but takes no more frames once it was drained: its lookahead thread has ended.
	 * The next frame opens a new instance. */
#ifdef AV_CODEC_CAP_ENCODER_FLUSH
	if (s->hardware && (s->avctx->codec->capabilities & AV_CODEC_CAP_ENCODER_FLUSH)) {
		avcodec_flush_buffers(s->avctx);
		return;
	}
#endif
	close_encoder(s);
}

#pragma mark - Public API

OSStatus VTCompressionSessionPrepareToEncodeFrames(VTCompressionSessionRef session)
{
	if (!is_session(session))
		return kVTParameterErr;
	pthread_mutex_lock(&session->lock);
	bool inv = session->invalidated;
	pthread_mutex_unlock(&session->lock);
	if (inv)
		/*
		 * QUIRK: PrepareToEncodeFrames on an invalidated session returns noErr, while EncodeFrame, CompleteFrames
		 * and the property calls return kVTInvalidSessionErr. Not documented. Evidence: black-box observation on
		 * macOS 26.7.3 and 10.14.4 (tier 2).
		 * Test: videotoolbox_compression, "prepare after invalidate".
		 */
		return noErr;
	__block OSStatus st = noErr;
	CFRetain(session);
	dispatch_sync(session->queue, ^{
		if (session->avctx == NULL)
			st = open_encoder(session);
	});
	CFRelease(session);
	return st;
}

static OSStatus submit(VTCS s, CVImageBufferRef buf, CMTime pts, CMTime dur, CFDictionaryRef props, void *refcon,
	VTEncodeInfoFlags *flagsOut, VTCompressionOutputHandler handler)
{
	if (flagsOut) *flagsOut = 0;
	if (!is_session(s) || buf == NULL || CFGetTypeID(buf) != CVPixelBufferGetTypeID())
		return kVTParameterErr;
	pthread_mutex_lock(&s->lock);
	bool inv = s->invalidated;
	pthread_mutex_unlock(&s->lock);
	if (inv)
		return kVTInvalidSessionErr;
	OSType f = CVPixelBufferGetPixelFormatType(buf);
	/* QUIRK: v408 is accepted here and fails in the callback. Black-box observation on macOS 27.3 (tier 2).
	 * Test: test_encode_formats_27. */
	if (!VTPixelTransferFormatSupported(f) && f != kCVPixelFormatType_4444YpCbCrA8)
		return kVTPixelTransferNotSupportedErr;

	EncItem *it = calloc(1, sizeof(EncItem));
	if (it == NULL)
		return kVTAllocationFailedErr;
	it->pixelBuffer = CVPixelBufferRetain(buf);
	it->pts = pts;
	it->duration = dur;
	it->refcon = refcon;
	if (props != NULL) {
		CFTypeRef fk = CFDictionaryGetValue(props, kVTEncodeFrameOptionKey_ForceKeyFrame);
		it->forceKey = fk != NULL && CFGetTypeID(fk) == CFBooleanGetTypeID() && CFBooleanGetValue(fk);
	}
	if (handler)
		it->handler = Block_copy(handler);
	/*
	 * A call from the session's own queue (an output callback) cannot wait for it.
	 * The wait has no timeout. The output callback runs on that queue, so a caller that holds a lock across this
	 * call while its callback takes the same lock deadlocks once three frames are waiting (before the slots the
	 * call never blocked). A timeout would turn a slow encoder (8K) into failed frames, where a hang shows in a
	 * backtrace; callers must not hold a lock the callback needs. Whether macOS blocks the caller the same way is
	 * not verified here.
	 */
	bool wait = dispatch_get_specific(&queueKey) != s;
	if (wait)
		dispatch_semaphore_wait(s->slots, DISPATCH_TIME_FOREVER);
	CFRetain(s);
	dispatch_async(s->queue, ^{
		encode_item(s, it);
		if (wait)
			dispatch_semaphore_signal(s->slots);
		CFRelease(s);
	});
	if (flagsOut) *flagsOut = kVTEncodeInfo_Asynchronous;
	return noErr;
}

OSStatus VTCompressionSessionEncodeFrame(VTCompressionSessionRef session, CVImageBufferRef imageBuffer,
	CMTime presentationTimeStamp, CMTime duration, CFDictionaryRef frameProperties, void *sourceFrameRefcon,
	VTEncodeInfoFlags *infoFlagsOut)
{
	return submit(session, imageBuffer, presentationTimeStamp, duration, frameProperties, sourceFrameRefcon, infoFlagsOut, NULL);
}

OSStatus VTCompressionSessionEncodeFrameWithOutputHandler(VTCompressionSessionRef session, CVImageBufferRef imageBuffer,
	CMTime presentationTimeStamp, CMTime duration, CFDictionaryRef frameProperties, VTEncodeInfoFlags *infoFlagsOut,
	VTCompressionOutputHandler outputHandler)
{
	if (outputHandler == NULL)
		return kVTParameterErr;
	return submit(session, imageBuffer, presentationTimeStamp, duration, frameProperties, NULL, infoFlagsOut, outputHandler);
}

OSStatus VTCompressionSessionCompleteFrames(VTCompressionSessionRef session, CMTime completeUntilPresentationTimeStamp)
{
	if (!is_session(session))
		return kVTParameterErr;
	pthread_mutex_lock(&session->lock);
	bool inv = session->invalidated;
	pthread_mutex_unlock(&session->lock);
	if (inv)
		return kVTInvalidSessionErr;
	if (dispatch_get_specific(&queueKey) == session) {
		complete_all(session);
		return noErr;
	}
	CFRetain(session);
	dispatch_sync(session->queue, ^{ complete_all(session); });
	CFRelease(session);
	return noErr;
}

void VTCompressionSessionInvalidate(VTCompressionSessionRef session)
{
	if (!is_session(session))
		return;
	pthread_mutex_lock(&session->lock);
	if (session->invalidated) {
		pthread_mutex_unlock(&session->lock);
		return;
	}
	session->invalidated = true;
	CVPixelBufferPoolRef pool = session->pool;
	session->pool = NULL;
	pthread_mutex_unlock(&session->lock);
	if (pool)
		CVPixelBufferPoolRelease(pool);
	if (dispatch_get_specific(&queueKey) == session)
		return; /* torn down when the last reference goes */
	CFRetain(session);
	dispatch_sync(session->queue, ^{ close_encoder(session); });
	CFRelease(session);
}
