/* SPDX-License-Identifier: GPL-3.0-only */
/* In-process driver for the vdec decode core: a clip's samples go through avcC -> description -> session -> VT, and frames come
 * back into a slot-like buffer (planes copied row by row at a 64-byte aligned bytesPerRow, as the provider's
 * deliver thread does) before they are hashed. Prints vref_nv12's line format in callback order, or sorted by pts.
 * Usage: vdec_driver 420v|420f|BGRA <clip> [sorted] */

#import <AVFoundation/AVFoundation.h>

#include "clip_samples.h"
#include "vdec_avcc.h"
#include "vdec_fmt.h"

typedef struct {
	vdec_out_fmt fmt;
	NSMutableArray<NSString *> *lines;
} driver;

static void die(NSString *msg)
{
	clip_die(msg.UTF8String);
}

static uint64_t fnv1a(uint64_t h, const uint8_t *p, size_t n)
{
	for (size_t i = 0; i < n; i++) {
		h ^= p[i];
		h *= 0x100000001b3ULL;
	}
	return h;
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
		die(@"invalid frame pts");
	uint64_t g = gcd64((uint64_t)t.value, (uint64_t)t.timescale);
	g = g ? g : 1;
	return [NSString stringWithFormat:@"%llu/%llu", (unsigned long long)((uint64_t)t.value / g),
	    (unsigned long long)((uint64_t)t.timescale / g)];
}

static size_t align64(size_t v)
{
	return (v + 63) & ~(size_t)63;
}

static void vt_cb(void *ctx, void *refcon, OSStatus st, VTDecodeInfoFlags info, CVImageBufferRef pb, CMTime pts, CMTime dur)
{
	(void)dur;
	driver *d = ctx;
	uint64_t token = (uint64_t)(uintptr_t)refcon;
	if (st || !pb || (info & kVTDecodeInfo_FrameDropped))
		die([NSString stringWithFormat:@"token %llu: VT status %d info %u", (unsigned long long)token, (int)st, (unsigned)info]);
	if (CVPixelBufferGetPixelFormatType(pb) != vdec_fmt_pixel_type(d->fmt))
		die(@"decoder returned another pixel format than requested");
	size_t w = CVPixelBufferGetWidth(pb), h = CVPixelBufferGetHeight(pb);
	int bgra = d->fmt == VDEC_OUT_BGRA;
	size_t np = bgra ? 1 : 2;
	if (CVPixelBufferGetPlaneCount(pb) != (bgra ? 0 : 2))
		die(@"unexpected plane count");
	if (CVPixelBufferLockBaseAddress(pb, kCVPixelBufferLock_ReadOnly) != kCVReturnSuccess)
		die(@"lock failed");
	uint64_t hash = 0xcbf29ce484222325ULL;
	for (size_t p = 0; p < np; p++) {
		size_t pw = bgra ? w : p ? ((w + 1) / 2) : w, ph = bgra || !p ? h : (h + 1) / 2;
		size_t row = pw * (bgra ? 4 : p ? 2 : 1);
		size_t sbpr = bgra ? CVPixelBufferGetBytesPerRow(pb) : CVPixelBufferGetBytesPerRowOfPlane(pb, p);
		const uint8_t *src = bgra ? CVPixelBufferGetBaseAddress(pb) : CVPixelBufferGetBaseAddressOfPlane(pb, p);
		size_t dbpr = align64(row);
		/* Poisoned, so a hash that reads the slot's padding differs from the reference. */
		NSMutableData *slot = [NSMutableData dataWithLength:dbpr * ph];
		memset(slot.mutableBytes, 0xA5, slot.length);
		if (sbpr < row)
			die(@"source bytes per row below the plane row");
		for (size_t y = 0; y < ph; y++)
			memcpy((uint8_t *)slot.mutableBytes + y * dbpr, src + y * sbpr, row);
		for (size_t y = 0; y < ph; y++)
			hash = fnv1a(hash, (const uint8_t *)slot.bytes + y * dbpr, row);
	}
	uint8_t cicp[3];
	vdec_fmt_cicp(pb, cicp);
	CVPixelBufferUnlockBaseAddress(pb, kCVPixelBufferLock_ReadOnly);
	uint32_t be = CFSwapInt32HostToBig(vdec_fmt_pixel_type(d->fmt));
	NSString *l = [NSString stringWithFormat:@"%llu %@ %zu %zu %.4s %u-%u-%u %016llx", (unsigned long long)token, rat(pts), w, h,
	    (const char *)&be, cicp[0], cicp[1], cicp[2], (unsigned long long)hash];
	@synchronized(d->lines) {
		[d->lines addObject:l];
	}
}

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
		if (argc < 3 || argc > 4 || (argc == 4 && strcmp(argv[3], "sorted")))
			die(@"usage: vdec_driver 420v|420f|BGRA <clip> [sorted]");
		driver d = { 0 };
		if (!strcmp(argv[1], "420v"))
			d.fmt = VDEC_OUT_420V;
		else if (!strcmp(argv[1], "420f"))
			d.fmt = VDEC_OUT_420F;
		else if (!strcmp(argv[1], "BGRA"))
			d.fmt = VDEC_OUT_BGRA;
		else
			die(@"unknown format");
		AVURLAsset *a = [AVURLAsset URLAssetWithURL:[NSURL fileURLWithPath:@(argv[2])] options:nil];
		NSData *avcc = clip_avcc(a);
		NSArray<ClipSample *> *samples = clip_samples(a);
		d.lines = [NSMutableArray array];

		CMVideoFormatDescriptionRef fd = NULL;
		OSStatus e = vdec_fmt_create_desc(avcc.bytes, avcc.length, &fd);
		if (e)
			die([NSString stringWithFormat:@"format description %d", (int)e]);
		/* ffmpeg always writes 4-byte lengths, so patch lengthSizeMinusOne to see that the parsed value reaches CoreMedia. */
		for (uint8_t lsm = 0; lsm < 4; lsm++) {
			if (lsm == 2)
				continue;
			NSMutableData *m = [avcc mutableCopy];
			((uint8_t *)m.mutableBytes)[4] = 0xfc | lsm;
			CMVideoFormatDescriptionRef pf = NULL;
			int nal = 0;
			if (vdec_fmt_create_desc(m.bytes, m.length, &pf) ||
			    CMVideoFormatDescriptionGetH264ParameterSetAtIndex(pf, 0, NULL, NULL, NULL, &nal) || nal != lsm + 1)
				die([NSString stringWithFormat:@"NAL length %d reached CoreMedia as %d", lsm + 1, nal]);
			CFRelease(pf);
		}
		VTDecompressionSessionRef s = NULL;
		e = vdec_fmt_session_create(fd, d.fmt, 0, vt_cb, &d, &s);
		if (e)
			die([NSString stringWithFormat:@"session create %d", (int)e]);
		CFTypeRef rt = NULL;
		if (VTSessionCopyProperty(s, kVTDecompressionPropertyKey_RealTime, NULL, &rt) || rt != kCFBooleanFalse)
			die(@"real-time mode is not off");
		CFRelease(rt);

		for (NSUInteger i = 0; i < samples.count; i++) {
			ClipSample *cs = samples[i];
			vdec_sample smp = { cs.pts, cs.dts, cs.sync, cs.data.bytes, cs.data.length, 0 };
			CMSampleBufferRef sb;
			e = vdec_fmt_make_sample(&smp, fd, &sb);
			if (e)
				die([NSString stringWithFormat:@"make sample %d", (int)e]);
			CFArrayRef att = CMSampleBufferGetSampleAttachmentsArray(sb, false);
			CFDictionaryRef ad = att && CFArrayGetCount(att) ? CFArrayGetValueAtIndex(att, 0) : NULL;
			if ((ad && CFDictionaryGetValue(ad, kCMSampleAttachmentKey_NotSync) == kCFBooleanTrue) == (bool)cs.sync)
				die(@"NotSync does not follow the keyframe flag");
			VTDecodeInfoFlags inf;
			e = VTDecompressionSessionDecodeFrame(s, sb, kVTDecodeFrame_EnableAsynchronousDecompression,
			    (void *)(uintptr_t)i, &inf);
			CFRelease(sb);
			if (e)
				die([NSString stringWithFormat:@"decode %d", (int)e]);
		}
		/* Both: Finish alone has returned before the last frame, and Wait alone leaves held-back reordered frames. */
		VTDecompressionSessionFinishDelayedFrames(s);
		VTDecompressionSessionWaitForAsynchronousFrames(s);
		VTDecompressionSessionInvalidate(s);
		CFRelease(s);
		CFRelease(fd);
		if (d.lines.count != samples.count)
			die(@"frame count differs from sample count");
		for (NSString *l in argc == 4 ? sortByPts(d.lines) : d.lines)
			printf("%s\n", l.UTF8String);
	}
	return 0;
}
