// CFLAGS: -framework AVFoundation -framework Foundation
// Copyright (C) 2026 Lubos Dolezel
//
// The asset reader, writer and image generator classes have the instance size of macOS: the public macOS SDK
// headers declare one private pointer for each of them (_internal, _priv or, for AVAssetReaderTrackOutput, a
// second one after its superclass's). On the 32-bit (fragile) Objective-C ABI an application's subclass places
// its own instance variables right after that size, so a bigger instance would overlap them.
#import <AVFoundation/AVFoundation.h>
#import <objc/runtime.h>
#include <stdio.h>

static int failures;

static void expectSize(Class cls, size_t pointers)
{
	size_t size = class_getInstanceSize(cls), expected = pointers * sizeof(void *);
	if (size != expected) {
		printf("FAIL: %s is %zu bytes, expected %zu\n", class_getName(cls), size, expected);
		failures++;
	}
}

int main(void)
{
	@autoreleasepool {
		// isa and the one private pointer
		expectSize([AVAssetWriter class], 2);
		expectSize([AVAssetWriterInput class], 2);
		expectSize([AVAssetWriterInputPixelBufferAdaptor class], 2);
		expectSize([AVAssetReader class], 2);
		expectSize([AVAssetReaderOutput class], 2);
		expectSize([AVAssetImageGenerator class], 2);
		expectSize([AVAssetExportSession class], 2);
		// AVAssetReaderOutput's and its own
		expectSize([AVAssetReaderTrackOutput class], 3);

		// The state behind the pointer works: properties set on a fresh object read back.
		AVAssetImageGenerator *generator = [AVAssetImageGenerator assetImageGeneratorWithAsset:[AVAsset assetWithURL:
			[NSURL fileURLWithPath:@"/nonexistent.mp4"]]];
		generator.maximumSize = CGSizeMake(64, 48);
		if (generator.maximumSize.width != 64 || generator.maximumSize.height != 48) {
			printf("FAIL: maximumSize does not read back\n");
			failures++;
		}
	}
	if (failures == 0)
		printf("OK\n");
	return failures != 0;
}
