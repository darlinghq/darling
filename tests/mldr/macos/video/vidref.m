/* SPDX-License-Identifier: GPL-3.0-only */
/* Host reference for the V0 video ladder: sample table and edit-applied timeline of a .mov via AVFoundation. */

#import <AVFoundation/AVFoundation.h>
#include <stdio.h>
#include <stdlib.h>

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
	return [NSString stringWithFormat:@"%llu/%llu", (unsigned long long)((uint64_t)t.value / g),
	    (unsigned long long)((uint64_t)t.timescale / g)];
}

static uint64_t fnv1a(const uint8_t *p, size_t n)
{
	uint64_t h = 0xcbf29ce484222325ULL;
	for (size_t i = 0; i < n; i++) {
		h ^= p[i];
		h *= 0x100000001b3ULL;
	}
	return h;
}

static void die(NSString *msg)
{
	fprintf(stderr, "vidref: %s\n", msg.UTF8String);
	exit(1);
}

static AVAssetTrack *videoTrack(AVURLAsset *a)
{
	AVAssetTrack *t = [a tracksWithMediaType:AVMediaTypeVideo].firstObject;
	if (!t)
		die(@"no video track");
	if (!t.canProvideSampleCursors)
		die(@"track cannot provide sample cursors");
	return t;
}

static NSString *fourccLine(AVAssetTrack *t)
{
	CMFormatDescriptionRef fd = (__bridge CMFormatDescriptionRef)t.formatDescriptions.firstObject;
	if (!fd)
		die(@"no format description");
	FourCharCode c = CFSwapInt32HostToBig(CMFormatDescriptionGetMediaSubType(fd));
	CMVideoDimensions d = CMVideoFormatDescriptionGetDimensions(fd);
	return [NSString stringWithFormat:@"%.4s %d %d", (const char *)&c, d.width, d.height];
}

typedef struct {
	long long off;
	long long len;
	CMTime dts;
	CMTime dur;
	long long chunkCount;
} Sample;

static NSArray<NSValue *> *walk(AVAssetTrack *t)
{
	NSMutableArray *out = [NSMutableArray array];
	AVSampleCursor *k = [t makeSampleCursorAtFirstSampleInDecodeOrder];
	if (!k)
		die(@"no sample cursor");
	do {
		AVSampleCursorStorageRange r = k.currentSampleStorageRange;
		Sample s = { r.offset, r.length, k.decodeTimeStamp, k.currentSampleDuration,
			k.currentChunkInfo.chunkSampleCount };
		[out addObject:[NSValue valueWithBytes:&s objCType:@encode(Sample)]];
	} while ([k stepInDecodeOrderByCount:1] == 1);
	return out;
}

static Sample at(NSArray<NSValue *> *w, NSUInteger i)
{
	Sample s;
	[w[i] getValue:&s];
	return s;
}

static NSString *hashAt(NSData *file, long long off, long long len)
{
	if (off < 0 || len < 0 || (unsigned long long)off + (unsigned long long)len > file.length)
		die(@"storage range outside the file");
	return [NSString stringWithFormat:@"%016llx",
	    (unsigned long long)fnv1a((const uint8_t *)file.bytes + off, (size_t)len)];
}

static NSArray<NSString *> *tableLines(AVAssetTrack *t, NSData *file, NSArray<NSString *> **hashes)
{
	NSArray<NSValue *> *w = walk(t);
	NSMutableArray *lines = [NSMutableArray array], *hs = [NSMutableArray array];
	for (NSUInteger i = 0; i < w.count; i++) {
		Sample s = at(w, i);
		NSString *h = hashAt(file, s.off, s.len);
		[hs addObject:h];
		[lines addObject:[NSString stringWithFormat:@"%lu %lld %lld %@ %@ %@", (unsigned long)i, s.off,
		    s.len, rat(s.dts), rat(s.dur), h]];
	}
	if ([NSSet setWithArray:hs].count != hs.count)
		die(@"duplicate sample hashes: the clip must make every frame unique");
	*hashes = hs;
	return lines;
}

static NSArray<NSString *> *timelineLines(AVURLAsset *a, AVAssetTrack *t, NSArray<NSString *> *tableHashes)
{
	NSError *err = nil;
	AVAssetReader *rd = [AVAssetReader assetReaderWithAsset:a error:&err];
	if (!rd)
		die(@"no asset reader");
	AVAssetReaderTrackOutput *o = [AVAssetReaderTrackOutput assetReaderTrackOutputWithTrack:t outputSettings:nil];
	[rd addOutput:o];
	if (![rd startReading])
		die(@"startReading failed");
	NSMutableArray *lines = [NSMutableArray array];
	CMSampleBufferRef sb;
	while ((sb = [o copyNextSampleBuffer])) {
		if (CMSampleBufferGetNumSamples(sb) == 0) {
			CFRelease(sb);
			continue;
		}
		CVImageBufferRef pb = CMSampleBufferGetImageBuffer(sb);
		if (!pb)
			die(@"sample buffer without an image buffer");
		size_t w = CVPixelBufferGetWidth(pb), h = CVPixelBufferGetHeight(pb);
		if (CVPixelBufferLockBaseAddress(pb, kCVPixelBufferLock_ReadOnly) != kCVReturnSuccess)
			die(@"lock failed");
		const uint8_t *base = CVPixelBufferGetBaseAddress(pb);
		size_t bpr = CVPixelBufferGetBytesPerRow(pb);
		if (bpr < w * 2)
			die(@"bytes per row below width*2");
		NSMutableData *raw = [NSMutableData dataWithCapacity:w * 2 * h];
		for (size_t y = 0; y < h; y++)
			[raw appendBytes:base + y * bpr length:w * 2];
		CVPixelBufferUnlockBaseAddress(pb, kCVPixelBufferLock_ReadOnly);
		NSString *hash = [NSString stringWithFormat:@"%016llx",
		    (unsigned long long)fnv1a(raw.bytes, raw.length)];
		NSUInteger idx = [tableHashes indexOfObject:hash];
		if (idx == NSNotFound)
			die(@"output bytes differ from the stored sample bytes (repacked)");
		[lines addObject:[NSString stringWithFormat:@"%lu %lu %@ %@", (unsigned long)lines.count,
		    (unsigned long)idx, rat(CMSampleBufferGetOutputPresentationTimeStamp(sb)), hash]];
		CFRelease(sb);
	}
	if (rd.status != AVAssetReaderStatusCompleted)
		die(@"reader did not complete");
	return lines;
}

static BOOL isBoundary(NSArray<NSValue *> *w, CMTime t)
{
	for (NSUInteger i = 0; i < w.count; i++)
		if (CMTimeCompare(at(w, i).dts, t) == 0)
			return YES;
	return NO;
}

static void assertShape(char mode, AVAssetTrack *t)
{
	NSArray<NSValue *> *w = walk(t);
	Sample last = at(w, w.count - 1);
	CMTime mediaEnd = CMTimeAdd(last.dts, last.dur);
	NSMutableSet *vals = [NSMutableSet set];
	for (NSUInteger i = 0; i < w.count; i++) {
		Sample s = at(w, i);
		[vals addObject:@(mode == 'a' ? s.chunkCount : (long long)(s.dur.value * 1000000 / s.dur.timescale))];
		if (mode == 'i' && (s.dts.value * 1000) % s.dts.timescale)
			return;
	}
	switch (mode) {
	case 'a':
	case 'b':
		if (vals.count < 2)
			die(mode == 'a' ? @"clip a has a single chunk size" : @"clip b has a single sample duration");
		return;
	case 'i':
		die(@"clip i has only whole movie ticks");
	}
	for (AVAssetTrackSegment *s in t.segments) {
		CMTimeRange src = s.timeMapping.source;
		if (mode == 'c' && s.empty)
			return;
		if (s.empty)
			continue;
		if (mode == 'd' && src.start.value != 0)
			return;
		if (mode == 'e' && src.start.value != 0 && !isBoundary(w, src.start))
			return;
		if (mode == 'f' && CMTimeCompare(CMTimeAdd(src.start, src.duration), mediaEnd) < 0)
			return;
	}
	die([NSString stringWithFormat:@"clip %c does not have its edit shape", mode]);
}

int main(int argc, char **argv)
{
	@autoreleasepool {
		if (argc != 3)
			die(@"usage: vidref table|timeline|assert-a..assert-f|assert-i <clip>");
		NSString *mode = @(argv[1]), *path = @(argv[2]);
		AVURLAsset *a = [AVURLAsset URLAssetWithURL:[NSURL fileURLWithPath:path] options:nil];
		AVAssetTrack *t = videoTrack(a);
		if ([mode hasPrefix:@"assert-"] && mode.length == 8) {
			assertShape((char)[mode characterAtIndex:7], t);
			return 0;
		}
		NSData *file = [NSData dataWithContentsOfFile:path options:NSDataReadingMappedIfSafe error:NULL];
		if (!file)
			die(@"cannot read the clip");
		NSArray<NSString *> *hashes;
		NSArray<NSString *> *lines = tableLines(t, file, &hashes);
		if ([mode isEqualToString:@"timeline"])
			lines = timelineLines(a, t, hashes);
		else if (![mode isEqualToString:@"table"])
			die(@"unknown mode");
		for (NSUInteger i = 0; i < lines.count; i++)
			printf("%s\n", lines[i].UTF8String);
		printf("%s\n", fourccLine(t).UTF8String);
	}
	return 0;
}
