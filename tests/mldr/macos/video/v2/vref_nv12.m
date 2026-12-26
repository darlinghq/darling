/* SPDX-License-Identifier: GPL-3.0-only */
/* Host reference for V2: decoded frames of an H.264 .mov as 420v, 420f or BGRA, one hashed line per frame:
 *   token pts w h fourcc cicp hash
 * `reader` is AVAssetReader output in presentation order (token "-"). `vt` is a hand-driven VideoToolbox session over the file's own
 * format description, in callback order with the token = decode index, or sorted by pts with a third argument `sorted`.
 * `samples <clip>` lists size and keyframe flag per sample. The hash is FNV-1a 64 over the planes in order, rows 0..h-1, each plane_w x bytes_per_sample bytes: padding is never read. */

#import <AVFoundation/AVFoundation.h>
#import <VideoToolbox/VideoToolbox.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "clip_samples.h"

static void die(NSString *msg)
{
	fprintf(stderr, "vref_nv12: %s\n", msg.UTF8String);
	exit(1);
}

static uint64_t gcd64(uint64_t a, uint64_t b)
{
	while (b) {
		uint64_t t = a % b;
		a = b;
		b = t;
	}
	return a;
}

static NSString *rat(CMTime t)
{
	if (!CMTIME_IS_NUMERIC(t) || t.timescale <= 0 || t.value < 0)
		return @"invalid";
	uint64_t g = gcd64((uint64_t)t.value, (uint64_t)t.timescale);
	g = g ? g : 1;
	return [NSString stringWithFormat:@"%llu/%llu", (unsigned long long)((uint64_t)t.value / g),
	    (unsigned long long)((uint64_t)t.timescale / g)];
}

static uint64_t fnv1a(uint64_t h, const uint8_t *p, size_t n)
{
	for (size_t i = 0; i < n; i++) {
		h ^= p[i];
		h *= 0x100000001b3ULL;
	}
	return h;
}

/* Written out here, not shared with the provider, so a table error in one cannot hide in the other. "Name#5" is how CoreVideo
 * spells a code point it has no constant for. */
static int code(CFTypeRef v, CFStringRef *keys, const int *codes, int n)
{
	int num;
	if (v && CFGetTypeID(v) == CFStringGetTypeID()) {
		char buf[64];
		if (CFStringGetCString(v, buf, sizeof buf, kCFStringEncodingUTF8) && strchr(buf, '#') &&
		    sscanf(strchr(buf, '#'), "#%d", &num) == 1)
			return num;
	}
	for (int i = 0; v && i < n; i++)
		if (CFEqual(v, keys[i]))
			return codes[i];
	return 2;
}

static NSString *cicpOf(CVPixelBufferRef pb)
{
	CFStringRef pk[] = { kCVImageBufferColorPrimaries_ITU_R_709_2, kCVImageBufferColorPrimaries_EBU_3213,
		kCVImageBufferColorPrimaries_SMPTE_C, kCVImageBufferColorPrimaries_ITU_R_2020,
		kCVImageBufferColorPrimaries_DCI_P3, kCVImageBufferColorPrimaries_P3_D65 };
	const int pc[] = { 1, 5, 6, 9, 11, 12 };
	/* ITU-T H.273 Table 3: 2020 at 10 bits is 14 (CoreVideo says 1; 12 bits would be 15, not tellable from the string). */
	CFStringRef tk[] = { kCVImageBufferTransferFunction_ITU_R_709_2, kCVImageBufferTransferFunction_ITU_R_2020,
		kCVImageBufferTransferFunction_SMPTE_240M_1995, kCVImageBufferTransferFunction_Linear,
		kCVImageBufferTransferFunction_sRGB, kCVImageBufferTransferFunction_SMPTE_ST_2084_PQ,
		kCVImageBufferTransferFunction_ITU_R_2100_HLG };
	const int tc[] = { 1, 14, 7, 8, 13, 16, 18 };
	CFStringRef mk[] = { kCVImageBufferYCbCrMatrix_ITU_R_709_2, kCVImageBufferYCbCrMatrix_ITU_R_601_4,
		kCVImageBufferYCbCrMatrix_SMPTE_240M_1995, kCVImageBufferYCbCrMatrix_ITU_R_2020 };
	const int mc[] = { 1, 6, 7, 9 };
	CFTypeRef p = CVBufferCopyAttachment(pb, kCVImageBufferColorPrimariesKey, NULL);
	CFTypeRef t = CVBufferCopyAttachment(pb, kCVImageBufferTransferFunctionKey, NULL);
	CFTypeRef m = CVBufferCopyAttachment(pb, kCVImageBufferYCbCrMatrixKey, NULL);
	NSString *s = [NSString stringWithFormat:@"%d-%d-%d", code(p, pk, pc, 6), code(t, tk, tc, 7), code(m, mk, mc, 4)];
	if (p)
		CFRelease(p);
	if (t)
		CFRelease(t);
	if (m)
		CFRelease(m);
	return s;
}

/* Hashes rows of row_bytes from a plane with stride bpr. */
static uint64_t plane_hash(uint64_t h, const uint8_t *b, size_t bpr, size_t row_bytes, size_t rows)
{
	for (size_t y = 0; y < rows; y++)
		h = fnv1a(h, b + y * bpr, row_bytes);
	return h;
}

/* The same plane repacked at another stride with the padding poisoned must hash alike: a hash that read padding would not. */
static uint64_t plane_hash_checked(uint64_t h, const uint8_t *b, size_t bpr, size_t row_bytes, size_t rows)
{
	if (bpr < row_bytes)
		die(@"bytes per row below the plane row");
	size_t stride = bpr + 64;
	NSMutableData *copy = [NSMutableData dataWithLength:stride * rows];
	memset(copy.mutableBytes, 0xA5, copy.length);
	for (size_t y = 0; y < rows; y++)
		memcpy((uint8_t *)copy.mutableBytes + y * stride, b + y * bpr, row_bytes);
	uint64_t r = plane_hash(h, b, bpr, row_bytes, rows);
	if (r != plane_hash(h, copy.bytes, stride, row_bytes, rows))
		die(@"the plane hash depends on padding");
	return r;
}

static NSString *line(NSString *token, CMTime pts, CVPixelBufferRef pb, OSType want)
{
	if (CVPixelBufferGetPixelFormatType(pb) != want)
		die(@"decoder returned another pixel format than requested");
	size_t w = CVPixelBufferGetWidth(pb), h = CVPixelBufferGetHeight(pb);
	if (CVPixelBufferLockBaseAddress(pb, kCVPixelBufferLock_ReadOnly) != kCVReturnSuccess)
		die(@"lock failed");
	uint64_t hash = 0xcbf29ce484222325ULL;
	if (want == kCVPixelFormatType_32BGRA) {
		hash = plane_hash_checked(hash, CVPixelBufferGetBaseAddress(pb), CVPixelBufferGetBytesPerRow(pb), w * 4, h);
	} else {
		if (CVPixelBufferGetPlaneCount(pb) != 2)
			die(@"NV12 buffer without two planes");
		for (size_t p = 0; p < 2; p++)
			hash = plane_hash_checked(hash, CVPixelBufferGetBaseAddressOfPlane(pb, p),
			    CVPixelBufferGetBytesPerRowOfPlane(pb, p), p ? ((w + 1) / 2) * 2 : w, p ? (h + 1) / 2 : h);
	}
	NSString *cicp = cicpOf(pb);
	CVPixelBufferUnlockBaseAddress(pb, kCVPixelBufferLock_ReadOnly);
	uint32_t be = CFSwapInt32HostToBig(want);
	return [NSString stringWithFormat:@"%@ %@ %zu %zu %.4s %@ %016llx", token, rat(pts), w, h, (const char *)&be, cicp,
	    (unsigned long long)hash];
}

static AVAssetTrack *videoTrack(AVURLAsset *a)
{
	AVAssetTrack *t = [a tracksWithMediaType:AVMediaTypeVideo].firstObject;
	if (!t)
		die(@"no video track");
	return t;
}

static NSArray<NSString *> *readerLines(AVURLAsset *a, OSType fmt)
{
	AVAssetReader *rd = [AVAssetReader assetReaderWithAsset:a error:NULL];
	AVAssetReaderTrackOutput *o = [AVAssetReaderTrackOutput assetReaderTrackOutputWithTrack:videoTrack(a)
	    outputSettings:@{ (id)kCVPixelBufferPixelFormatTypeKey : @(fmt) }];
	if (!rd)
		die(@"no asset reader");
	[rd addOutput:o];
	if (![rd startReading])
		die(@"startReading failed");
	NSMutableArray *out = [NSMutableArray array];
	CMSampleBufferRef sb;
	while ((sb = [o copyNextSampleBuffer])) {
		CVImageBufferRef pb = CMSampleBufferGetImageBuffer(sb);
		if (pb)
			[out addObject:line(@"-", CMSampleBufferGetOutputPresentationTimeStamp(sb), pb, fmt)];
		CFRelease(sb);
	}
	if (rd.status != AVAssetReaderStatusCompleted)
		die(@"reader did not complete");
	return out;
}

static NSMutableArray<NSString *> *gLines;
static OSType gFmt;

static void vtcb(void *r, void *refcon, OSStatus st, VTDecodeInfoFlags f, CVImageBufferRef ib, CMTime pts, CMTime d)
{
	(void)r;
	(void)d;
	if (st || !ib || (f & kVTDecodeInfo_FrameDropped))
		die([NSString stringWithFormat:@"VT callback status %d", (int)st]);
	NSString *l = line([NSString stringWithFormat:@"%lu", (unsigned long)refcon], pts, ib, gFmt);
	@synchronized(gLines) {
		[gLines addObject:l];
	}
}

/* One-sample sample buffer over a private copy of the bytes. */
static CMSampleBufferRef make_sample(ClipSample *s, CMFormatDescriptionRef fd)
{
	CMBlockBufferRef bb = NULL;
	size_t sz = s.data.length;
	if (CMBlockBufferCreateWithMemoryBlock(NULL, NULL, sz, NULL, NULL, 0, sz, kCMBlockBufferAssureMemoryNowFlag, &bb) ||
	    CMBlockBufferReplaceDataBytes(s.data.bytes, bb, 0, sz))
		die(@"block buffer failed");
	CMSampleTimingInfo ti = { kCMTimeInvalid, s.pts, s.dts };
	CMSampleBufferRef sb = NULL;
	OSStatus e = CMSampleBufferCreateReady(NULL, bb, fd, 1, 1, &ti, 1, &sz, &sb);
	CFRelease(bb);
	if (e)
		die(@"sample buffer create failed");
	if (!s.sync) {
		CFArrayRef att = CMSampleBufferGetSampleAttachmentsArray(sb, true);
		CFDictionarySetValue((CFMutableDictionaryRef)CFArrayGetValueAtIndex(att, 0), kCMSampleAttachmentKey_NotSync,
		    kCFBooleanTrue);
	}
	return sb;
}

static NSArray<NSString *> *vtLines(AVURLAsset *a, OSType fmt)
{
	AVAssetTrack *t = videoTrack(a);
	NSArray<ClipSample *> *samples = clip_samples(a);
	CMFormatDescriptionRef fd = (__bridge CMFormatDescriptionRef)t.formatDescriptions.firstObject;
	gLines = [NSMutableArray array];
	gFmt = fmt;
	VTDecompressionOutputCallbackRecord rec = { vtcb, NULL };
	VTDecompressionSessionRef s = NULL;
	NSDictionary *attrs = @{ (id)kCVPixelBufferPixelFormatTypeKey : @(fmt) };
	OSStatus e = VTDecompressionSessionCreate(NULL, fd, NULL, (__bridge CFDictionaryRef)attrs, &rec, &s);
	if (e)
		die([NSString stringWithFormat:@"session create %d", (int)e]);
	for (uintptr_t i = 0; i < samples.count; i++) {
		CMSampleBufferRef sb = make_sample(samples[i], fd);
		VTDecodeInfoFlags inf;
		e = VTDecompressionSessionDecodeFrame(s, sb, kVTDecodeFrame_EnableAsynchronousDecompression, (void *)i, &inf);
		if (e)
			die([NSString stringWithFormat:@"decode %d", (int)e]);
		CFRelease(sb);
	}
	VTDecompressionSessionFinishDelayedFrames(s);
	VTDecompressionSessionWaitForAsynchronousFrames(s);
	VTDecompressionSessionInvalidate(s);
	CFRelease(s);
	if (gLines.count != samples.count)
		die(@"frame count differs from sample count");
	return gLines;
}

/* pts is column 1 as n/d; compare as a cross product through long double so no division order decides ties. */
static NSArray<NSString *> *sortByPts(NSArray<NSString *> *in)
{
	return [in sortedArrayUsingComparator:^NSComparisonResult(NSString *x, NSString *y) {
		long long xn = 0, xd = 1, yn = 0, yd = 1;
		if (sscanf([x componentsSeparatedByString:@" "][1].UTF8String, "%lld/%lld", &xn, &xd) != 2 ||
		    sscanf([y componentsSeparatedByString:@" "][1].UTF8String, "%lld/%lld", &yn, &yd) != 2)
			die(@"a frame line without a numeric pts");
		__int128 l = (__int128)xn * yd, r = (__int128)yn * xd;
		return l < r ? NSOrderedAscending : l > r ? NSOrderedDescending : NSOrderedSame;
	}];
}

int main(int argc, char **argv)
{
	@autoreleasepool {
		if (argc == 3 && !strcmp(argv[1], "samples")) {
			/* size and sync flag per sample in decode order, to be diffed against ffprobe's packets */
			for (ClipSample *cs in clip_samples([AVURLAsset URLAssetWithURL:[NSURL fileURLWithPath:@(argv[2])] options:nil]))
				printf("%lu %s\n", (unsigned long)cs.data.length, cs.sync ? "K" : "_");
			return 0;
		}
		if (argc < 4 || argc > 5)
			die(@"usage: vref_nv12 reader|vt 420v|420f|BGRA <clip> [sorted] | samples <clip>");
		NSString *mode = @(argv[1]), *f = @(argv[2]);
		OSType fmt = [f isEqualToString:@"420v"] ? kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange
		    : [f isEqualToString:@"420f"] ? kCVPixelFormatType_420YpCbCr8BiPlanarFullRange
		    : [f isEqualToString:@"BGRA"] ? kCVPixelFormatType_32BGRA : 0;
		if (!fmt)
			die(@"unknown format");
		AVURLAsset *a = [AVURLAsset URLAssetWithURL:[NSURL fileURLWithPath:@(argv[3])] options:nil];
		NSArray<NSString *> *lines;
		if ([mode isEqualToString:@"reader"])
			lines = readerLines(a, fmt);
		else if ([mode isEqualToString:@"vt"])
			lines = vtLines(a, fmt);
		else
			die(@"unknown mode");
		if (argc == 5) {
			if (strcmp(argv[4], "sorted"))
				die(@"unknown option");
			lines = sortByPts(lines);
		}
		if (!lines.count)
			die(@"no frames");
		for (NSString *l in lines)
			printf("%s\n", l.UTF8String);
	}
	return 0;
}
