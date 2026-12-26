/* SPDX-License-Identifier: GPL-3.0-only */
/* Host demux for the V2 host tools: the compressed samples of a one-edit .mov in decode order with edit-applied output PTS,
 * and the avcC. The guest later does this with qt_mov_probe.c; the decode paths under test start after this point. */
#ifndef CLIP_SAMPLES_H
#define CLIP_SAMPLES_H

#import <AVFoundation/AVFoundation.h>
#include <stdio.h>
#include <stdlib.h>

@interface ClipSample : NSObject
@property NSData *data;
@property CMTime pts, dts;
@property BOOL sync;
@end
@implementation ClipSample
@end

static inline void clip_die(const char *msg)
{
	fprintf(stderr, "%s\n", msg);
	exit(1);
}

static inline AVAssetTrack *clip_track(AVURLAsset *a)
{
	AVAssetTrack *t = [a tracksWithMediaType:AVMediaTypeVideo].firstObject;
	if (!t)
		clip_die("no video track");
	return t;
}

static inline NSData *clip_avcc(AVURLAsset *a)
{
	CMFormatDescriptionRef fd = (__bridge CMFormatDescriptionRef)clip_track(a).formatDescriptions.firstObject;
	NSDictionary *atoms = (__bridge NSDictionary *)CMFormatDescriptionGetExtension(fd,
	    kCMFormatDescriptionExtension_SampleDescriptionExtensionAtoms);
	NSData *avcc = atoms[@"avcC"];
	if (!avcc)
		clip_die("no avcC in the format description");
	return avcc;
}

static inline NSArray<ClipSample *> *clip_samples(AVURLAsset *a)
{
	AVAssetTrack *t = clip_track(a);
	NSArray<AVAssetTrackSegment *> *segs = t.segments;
	if (segs.count != 1 || segs[0].empty)
		clip_die("the clip must have exactly one non-empty edit");
	CMTimeMapping m = segs[0].timeMapping;
	/* A scaled edit would make shifting the pts wrong. */
	if (CMTimeCompare(m.target.duration, m.source.duration))
		clip_die("the edit changes the speed");
	CMTime shift = CMTimeSubtract(m.target.start, m.source.start);
	AVAssetReader *rd = [AVAssetReader assetReaderWithAsset:a error:NULL];
	AVAssetReaderTrackOutput *o = [AVAssetReaderTrackOutput assetReaderTrackOutputWithTrack:t outputSettings:nil];
	[rd addOutput:o];
	if (!rd || ![rd startReading])
		clip_die("startReading failed");
	NSMutableArray *out = [NSMutableArray array];
	CMSampleBufferRef sb;
	while ((sb = [o copyNextSampleBuffer])) {
		/* For these clips the reader hands out one sample per buffer, or an empty one at the end. */
		CMItemCount n = CMSampleBufferGetNumSamples(sb);
		if (n > 1)
			clip_die("a sample buffer with more than one sample");
		if (n == 0) {
			CFRelease(sb);
			continue;
		}
		CMSampleTimingInfo ti;
		CMItemCount got = 0;
		CMBlockBufferRef bb = CMSampleBufferGetDataBuffer(sb);
		CFArrayRef att = CMSampleBufferGetSampleAttachmentsArray(sb, false);
		if (CMSampleBufferGetSampleTimingInfoArray(sb, 1, &ti, &got) || got != 1 || !bb)
			clip_die("sample timing or data missing");
		size_t sz = CMSampleBufferGetSampleSize(sb, 0);
		NSMutableData *d = [NSMutableData dataWithLength:sz];
		if (CMBlockBufferCopyDataBytes(bb, 0, sz, d.mutableBytes))
			clip_die("sample copy failed");
		ClipSample *s = [ClipSample new];
		s.data = d;
		s.pts = CMTimeAdd(ti.presentationTimeStamp, shift);
		s.dts = ti.decodeTimeStamp;
		CFDictionaryRef ad = att ? CFArrayGetValueAtIndex(att, 0) : NULL;
		s.sync = !(ad && CFDictionaryGetValue(ad, kCMSampleAttachmentKey_NotSync) == kCFBooleanTrue);
		[out addObject:s];
		CFRelease(sb);
	}
	if (rd.status != AVAssetReaderStatusCompleted || !out.count)
		clip_die("reader did not complete");
	return out;
}

#endif
