// CFLAGS: -framework Foundation -framework AVFoundation -framework CoreMedia -framework CoreVideo
// ARGS: tests/avplayer-fixtures/hlg-h264-high10.mp4 tests/avplayer-fixtures/redblue-h264.mp4
// Copyright (C) 2026 Darling developers
//
// The format description of an AVURLAsset video track carries what the stream states, as the one an
// AVAssetReader delivers does: the codec configuration atom, and range, bit depth and colour. Both
// descriptions must have equal extensions. Arguments: a colour-tagged file and an untagged one.
// hlg-h264-high10.mp4 (1.6 KB; 10-bit, full range, BT.2020 primaries and matrix, HLG) was made with
//   ffmpeg -f lavfi -i color=c=red:s=64x64:r=10:d=0.5 -vf format=yuv420p10le -c:v libx264 -profile:v high10
//     -preset ultrafast -x264-params colorprim=bt2020:transfer=arib-std-b67:colormatrix=bt2020nc:fullrange=on
//     -tag:v avc1 -movflags +faststart -an hlg-h264-high10.mp4
// redblue-h264.mp4 states no colour. Exit 77 means SKIP (no file or cannot be opened).
#import <AVFoundation/AVFoundation.h>
#import <CoreMedia/CoreMedia.h>
#import <CoreVideo/CoreVideo.h>
#include <stdio.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static NSDictionary *assetExtensions(NSString *path, AVURLAsset **assetOut, AVAssetTrack **trackOut)
{
	AVURLAsset *asset = [AVURLAsset URLAssetWithURL:[NSURL fileURLWithPath:path] options:nil];
	AVAssetTrack *track = [[asset tracksWithMediaType:AVMediaTypeVideo] firstObject];
	*assetOut = asset;
	*trackOut = track;
	CMFormatDescriptionRef description = (CMFormatDescriptionRef)[track.formatDescriptions firstObject];
	return description ? (NSDictionary *)CMFormatDescriptionGetExtensions(description) : nil;
}

int main(int argc, char **argv)
{
	@autoreleasepool {
		if (argc < 3) {
			printf("SKIP: pass a colour-tagged and an untagged video file\n");
			return 77;
		}
		AVURLAsset *asset;
		AVAssetTrack *track;
		NSDictionary *ext = assetExtensions([NSString stringWithUTF8String:argv[1]], &asset, &track);
		if (!track) {
			printf("SKIP: no video track\n");
			return 77;
		}
		NSDictionary *atoms = ext[(id)kCMFormatDescriptionExtension_SampleDescriptionExtensionAtoms];
		CHECK(atoms[@"avcC"] != nil || atoms[@"hvcC"] != nil);
		CHECK([ext[(id)kCMFormatDescriptionExtension_FullRangeVideo] isEqual:@YES]);
		CHECK([ext[(id)kCMFormatDescriptionExtension_BitsPerComponent] isEqual:@10]);
		CHECK([ext[(id)kCVImageBufferColorPrimariesKey] isEqual:@"ITU_R_2020"]);
		CHECK([ext[(id)kCVImageBufferTransferFunctionKey] isEqual:@"ITU_R_2100_HLG"]);
		CHECK([ext[(id)kCVImageBufferYCbCrMatrixKey] isEqual:@"ITU_R_2020"]);

		AVAssetReader *reader = [AVAssetReader assetReaderWithAsset:asset error:NULL];
		AVAssetReaderTrackOutput *output = [AVAssetReaderTrackOutput assetReaderTrackOutputWithTrack:track outputSettings:nil];
		[reader addOutput:output];
		CHECK([reader startReading]);
		CMSampleBufferRef sample = [output copyNextSampleBuffer];
		CHECK(sample != NULL);
		if (sample) {
			CMFormatDescriptionRef fromReader = CMSampleBufferGetFormatDescription(sample);
			CFDictionaryRef readerExt = fromReader ? CMFormatDescriptionGetExtensions(fromReader) : NULL;
			CHECK(ext && readerExt && CFEqual(ext, readerExt));
			CFRelease(sample);
		}

		NSDictionary *plain = assetExtensions([NSString stringWithUTF8String:argv[2]], &asset, &track);
		CHECK(track != nil);
		CHECK(plain[(id)kCMFormatDescriptionExtension_FullRangeVideo] == nil);
		CHECK(plain[(id)kCVImageBufferColorPrimariesKey] == nil);
		CHECK(plain[(id)kCVImageBufferTransferFunctionKey] == nil);
		CHECK(plain[(id)kCVImageBufferYCbCrMatrixKey] == nil);
	}
	printf(g_failures ? "FAILED\n" : "OK\n");
	return g_failures ? 1 : 0;
}
