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
 * The encoder specification of VTCompressionSessionCreate: a session that requires a hardware encoder exists exactly
 * when VTCopyVideoEncoderList lists a hardware H.264 encoder, it reports that encoder through
 * kVTCompressionPropertyKey_UsingHardwareAcceleratedVideoEncoder and kVTCompressionPropertyKey_EncoderID, and the
 * frames it encodes decode back. A session that only enables one always exists and falls back to a software
 * encoder. Exit status 77 means SKIP (no host encoder at all).
 */

#include <VideoToolbox/VideoToolbox.h>
#include <CoreMedia/CoreMedia.h>
#include <CoreVideo/CoreVideo.h>
#include <pthread.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

#define CHECK(cond) do { \
	if (!(cond)) { \
		failures++; \
		printf("FAIL line %d: %s\n", __LINE__, #cond); \
	} \
} while (0)

#define W 320
#define H 240
#define NFRAMES 20

typedef struct Out {
	pthread_mutex_t lock;
	int count;
	CMSampleBufferRef sb[NFRAMES];
	OSStatus status;
} Out;

static void out_callback(void *ref, void *src, OSStatus st, VTEncodeInfoFlags fl, CMSampleBufferRef sb)
{
	Out *o = ref;
	pthread_mutex_lock(&o->lock);
	if (st != noErr)
		o->status = st;
	if (sb != NULL && o->count < NFRAMES)
		o->sb[o->count++] = (CMSampleBufferRef)CFRetain(sb);
	pthread_mutex_unlock(&o->lock);
}

typedef struct Dec {
	pthread_mutex_t lock;
	int frames;
	double lumaError; /* largest mean absolute luma difference of a frame */
} Dec;

/* A gradient that moves with the frame number. */
static uint8_t luma_at(int n, int x, int y)
{
	return (uint8_t)(16 + ((x + y + n * 4) % 200));
}

static void dec_callback(void *ref, void *src, OSStatus st, VTDecodeInfoFlags fl, CVImageBufferRef img, CMTime pts, CMTime dur)
{
	Dec *d = ref;
	if (st != noErr || img == NULL)
		return;
	int n = (int)(long)src;
	CVPixelBufferLockBaseAddress(img, kCVPixelBufferLock_ReadOnly);
	const uint8_t *y = CVPixelBufferIsPlanar(img) ? CVPixelBufferGetBaseAddressOfPlane(img, 0) : NULL;
	size_t stride = CVPixelBufferIsPlanar(img) ? CVPixelBufferGetBytesPerRowOfPlane(img, 0) : 0;
	double sum = 0;
	if (y != NULL) {
		for (int r = 0; r < H; r++)
			for (int c = 0; c < W; c++)
				sum += fabs((double)y[r * stride + c] - luma_at(n, c, r));
	}
	CVPixelBufferUnlockBaseAddress(img, kCVPixelBufferLock_ReadOnly);
	pthread_mutex_lock(&d->lock);
	d->frames++;
	double e = y != NULL ? sum / (W * H) : 255;
	if (e > d->lumaError)
		d->lumaError = e;
	pthread_mutex_unlock(&d->lock);
}

static CVPixelBufferRef make_frame(int n)
{
	CVPixelBufferRef pb = NULL;
	CVPixelBufferCreate(NULL, W, H, kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange, NULL, &pb);
	CVPixelBufferLockBaseAddress(pb, 0);
	uint8_t *y = CVPixelBufferGetBaseAddressOfPlane(pb, 0);
	size_t ys = CVPixelBufferGetBytesPerRowOfPlane(pb, 0);
	uint8_t *uv = CVPixelBufferGetBaseAddressOfPlane(pb, 1);
	size_t uvs = CVPixelBufferGetBytesPerRowOfPlane(pb, 1);
	for (int r = 0; r < H; r++)
		for (int c = 0; c < W; c++)
			y[r * ys + c] = luma_at(n, c, r);
	for (int r = 0; r < H / 2; r++)
		for (int c = 0; c < W / 2; c++) {
			uv[r * uvs + 2 * c] = 100;
			uv[r * uvs + 2 * c + 1] = 150;
		}
	CVPixelBufferUnlockBaseAddress(pb, 0);
	return pb;
}

static CFDictionaryRef spec_with(CFStringRef key, CFTypeRef value)
{
	return CFDictionaryCreate(NULL, (const void **)&key, &value, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
}

/* The ID of the hardware H.264 encoder in the encoder list, or NULL. Also tells whether a software one is listed. */
static CFStringRef listed_hardware_encoder(bool *softwareListed)
{
	CFArrayRef list = NULL;
	CFStringRef hw = NULL;
	*softwareListed = false;
	CHECK(VTCopyVideoEncoderList(NULL, &list) == noErr && list != NULL);
	for (CFIndex i = 0; list != NULL && i < CFArrayGetCount(list); i++) {
		CFDictionaryRef e = CFArrayGetValueAtIndex(list, i);
		int32_t type = 0;
		CFNumberRef t = CFDictionaryGetValue(e, kVTVideoEncoderList_CodecType);
		if (t == NULL || !CFNumberGetValue(t, kCFNumberSInt32Type, &type) || type != kCMVideoCodecType_H264)
			continue;
		CFBooleanRef isHW = CFDictionaryGetValue(e, kVTVideoEncoderList_IsHardwareAccelerated);
		if (isHW != NULL && CFBooleanGetValue(isHW))
			hw = CFRetain(CFDictionaryGetValue(e, kVTVideoEncoderList_EncoderID));
		else
			*softwareListed = true;
	}
	if (list != NULL)
		CFRelease(list);
	return hw;
}

static bool session_uses_hardware(VTCompressionSessionRef s)
{
	CFBooleanRef v = NULL;
	CHECK(VTSessionCopyProperty(s, kVTCompressionPropertyKey_UsingHardwareAcceleratedVideoEncoder, NULL, &v) == noErr);
	CHECK(v != NULL && CFGetTypeID(v) == CFBooleanGetTypeID());
	bool r = v != NULL && CFBooleanGetValue(v);
	if (v != NULL)
		CFRelease(v);
	return r;
}

/* Encodes NFRAMES frames in real time mode and decodes them back. */
static void encode_decode(CFDictionaryRef spec, const char *what)
{
	Out out;
	memset(&out, 0, sizeof(out));
	pthread_mutex_init(&out.lock, NULL);
	VTCompressionSessionRef s = NULL;
	OSStatus st = VTCompressionSessionCreate(NULL, W, H, kCMVideoCodecType_H264, spec, NULL, NULL, out_callback, &out, &s);
	CHECK(st == noErr && s != NULL);
	if (s == NULL)
		return;
	int bitrate = 2000000, keyint = 10;
	CFNumberRef br = CFNumberCreate(NULL, kCFNumberIntType, &bitrate);
	CFNumberRef ki = CFNumberCreate(NULL, kCFNumberIntType, &keyint);
	CHECK(VTSessionSetProperty(s, kVTCompressionPropertyKey_RealTime, kCFBooleanTrue) == noErr);
	CHECK(VTSessionSetProperty(s, kVTCompressionPropertyKey_AllowFrameReordering, kCFBooleanFalse) == noErr);
	CHECK(VTSessionSetProperty(s, kVTCompressionPropertyKey_AverageBitRate, br) == noErr);
	CHECK(VTSessionSetProperty(s, kVTCompressionPropertyKey_MaxKeyFrameInterval, ki) == noErr);
	CHECK(VTSessionSetProperty(s, kVTCompressionPropertyKey_ProfileLevel, kVTProfileLevel_H264_Main_AutoLevel) == noErr);
	CFRelease(br);
	CFRelease(ki);
	for (int n = 0; n < NFRAMES; n++) {
		CVPixelBufferRef pb = make_frame(n);
		CHECK(VTCompressionSessionEncodeFrame(s, pb, CMTimeMake(n, 30), CMTimeMake(1, 30), NULL, (void *)(long)n, NULL) == noErr);
		CFRelease(pb);
	}
	CHECK(VTCompressionSessionCompleteFrames(s, kCMTimeInvalid) == noErr);
	CHECK(out.status == noErr);
	CHECK(out.count == NFRAMES);

	if (out.count > 0) {
		CMFormatDescriptionRef fd = CMSampleBufferGetFormatDescription(out.sb[0]);
		CFDictionaryRef atoms = fd ? CMFormatDescriptionGetExtension(fd, kCMFormatDescriptionExtension_SampleDescriptionExtensionAtoms) : NULL;
		CFDataRef avcC = atoms ? CFDictionaryGetValue(atoms, CFSTR("avcC")) : NULL;
		CHECK(avcC != NULL && CFDataGetLength(avcC) > 8 && CFDataGetBytePtr(avcC)[0] == 1);
		/* Main profile, as the ProfileLevel property asked */
		CHECK(avcC != NULL && CFDataGetLength(avcC) > 1 && CFDataGetBytePtr(avcC)[1] == 77);

		Dec dec;
		memset(&dec, 0, sizeof(dec));
		pthread_mutex_init(&dec.lock, NULL);
		VTDecompressionOutputCallbackRecord rec = { dec_callback, &dec };
		VTDecompressionSessionRef ds = NULL;
		CHECK(VTDecompressionSessionCreate(NULL, (CMVideoFormatDescriptionRef)fd, NULL, NULL, &rec, &ds) == noErr);
		for (int i = 0; ds != NULL && i < out.count; i++) {
			CMTime pts = CMSampleBufferGetPresentationTimeStamp(out.sb[i]);
			CHECK(VTDecompressionSessionDecodeFrame(ds, out.sb[i], 0, (void *)(long)pts.value, NULL) == noErr);
		}
		if (ds != NULL) {
			VTDecompressionSessionWaitForAsynchronousFrames(ds);
			VTDecompressionSessionInvalidate(ds);
			CFRelease(ds);
		}
		printf("  %s: %d frames decoded, largest mean luma error %.2f\n", what, dec.frames, dec.lumaError);
		CHECK(dec.frames == NFRAMES);
		CHECK(dec.lumaError < 8);
	}
	for (int i = 0; i < out.count; i++)
		CFRelease(out.sb[i]);
	VTCompressionSessionInvalidate(s);
	CFRelease(s);
}

int main(void)
{
	setvbuf(stdout, NULL, _IOLBF, 0);
	bool softwareListed;
	CFStringRef hwID = listed_hardware_encoder(&softwareListed);
	if (hwID == NULL && !softwareListed) {
		printf("SKIP: no H.264 encoder\n");
		return 77;
	}
	printf("hardware H.264 encoder: %s\n", hwID != NULL ? "listed" : "not listed");
	if (hwID != NULL) {
		char b[128] = "";
		CFStringGetCString(hwID, b, sizeof(b), kCFStringEncodingUTF8);
		printf("  its ID: %s\n", b);
	}

	VTCompressionSessionRef s = NULL;
	OSStatus st;

	/* Without a specification: a session exists */
	st = VTCompressionSessionCreate(NULL, W, H, kCMVideoCodecType_H264, NULL, NULL, NULL, NULL, NULL, &s);
	CHECK(st == noErr && s != NULL);
	if (s != NULL) {
		VTCompressionSessionInvalidate(s);
		CFRelease(s);
		s = NULL;
	}

	/* A required hardware encoder: exists exactly when one is listed, and says so */
	CFDictionaryRef require = spec_with(kVTVideoEncoderSpecification_RequireHardwareAcceleratedVideoEncoder, kCFBooleanTrue);
	st = VTCompressionSessionCreate(NULL, W, H, kCMVideoCodecType_H264, require, NULL, NULL, NULL, NULL, &s);
	if (hwID != NULL) {
		CHECK(st == noErr && s != NULL);
		if (s != NULL) {
			CHECK(session_uses_hardware(s));
			CFStringRef id = NULL;
			CHECK(VTSessionCopyProperty(s, kVTCompressionPropertyKey_EncoderID, NULL, &id) == noErr && id != NULL && CFEqual(id, hwID));
			if (id != NULL)
				CFRelease(id);
		}
	} else {
		CHECK(st == kVTCouldNotFindVideoEncoderErr && s == NULL);
	}
	if (s != NULL) {
		VTCompressionSessionInvalidate(s);
		CFRelease(s);
		s = NULL;
	}
	{
		CFStringRef eid = NULL;
		st = VTCopySupportedPropertyDictionaryForEncoder(W, H, kCMVideoCodecType_H264, require, &eid, NULL);
		CHECK(hwID != NULL ? st == noErr && eid != NULL && CFEqual(eid, hwID) : st == kVTCouldNotFindVideoEncoderErr);
		if (eid != NULL)
			CFRelease(eid);
	}
	if (hwID != NULL)
		encode_decode(require, "required hardware encoder");
	CFRelease(require);

	/* The hardware encoder asked for by its ID */
	if (hwID != NULL) {
		CFDictionaryRef byID = spec_with(kVTVideoEncoderSpecification_EncoderID, hwID);
		st = VTCompressionSessionCreate(NULL, W, H, kCMVideoCodecType_H264, byID, NULL, NULL, NULL, NULL, &s);
		CHECK(st == noErr && s != NULL);
		if (s != NULL) {
			CHECK(session_uses_hardware(s));
			VTCompressionSessionInvalidate(s);
			CFRelease(s);
			s = NULL;
		}
		CFRelease(byID);
	}

	/* An enabled hardware encoder: always a session, hardware when there is one */
	if (softwareListed || hwID != NULL) {
		CFDictionaryRef enable = spec_with(kVTVideoEncoderSpecification_EnableHardwareAcceleratedVideoEncoder, kCFBooleanTrue);
		st = VTCompressionSessionCreate(NULL, W, H, kCMVideoCodecType_H264, enable, NULL, NULL, NULL, NULL, &s);
		CHECK(st == noErr && s != NULL);
		if (s != NULL) {
			CHECK(session_uses_hardware(s) == (hwID != NULL));
			VTCompressionSessionInvalidate(s);
			CFRelease(s);
			s = NULL;
		}
		encode_decode(enable, "enabled hardware encoder");
		CFRelease(enable);
	}

	/* A disabled hardware encoder: a software session */
	if (softwareListed) {
		CFDictionaryRef disable = spec_with(kVTVideoEncoderSpecification_EnableHardwareAcceleratedVideoEncoder, kCFBooleanFalse);
		st = VTCompressionSessionCreate(NULL, W, H, kCMVideoCodecType_H264, disable, NULL, NULL, NULL, NULL, &s);
		CHECK(st == noErr && s != NULL);
		if (s != NULL) {
			CHECK(!session_uses_hardware(s));
			VTCompressionSessionInvalidate(s);
			CFRelease(s);
			s = NULL;
		}
		encode_decode(disable, "software encoder");
		CFRelease(disable);
	}

	if (hwID != NULL)
		CFRelease(hwID);
	if (failures == 0)
		printf("OK\n");
	return failures ? 1 : 0;
}
