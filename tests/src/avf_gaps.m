// CFLAGS: -framework Foundation -framework AVFoundation
// Copyright (C) 2026 Darling developers
//
// AVURLAssetShouldParseExternalSphericalTagsKey, which Xcode binds. The header gives no string value, so it is
// the symbol name. Also checks that AVAssetPlaybackAssistant reports no options for an asset it cannot read, as
// AVAssetPlaybackAssistant.h says. Prints PASS, or the failures with a non-zero exit status.
#import <AVFoundation/AVFoundation.h>
#import <Foundation/Foundation.h>
#include <stdio.h>

static int g_failures = 0;
#define EXPECT(c, msg) do { if (!(c)) { printf("FAIL: %s\n", msg); g_failures++; } } while (0)

int main(void)
{
	@autoreleasepool {
		EXPECT([AVURLAssetShouldParseExternalSphericalTagsKey isEqual:@"AVURLAssetShouldParseExternalSphericalTagsKey"], "ShouldParseExternalSphericalTagsKey");

		AVURLAsset *asset = [AVURLAsset URLAssetWithURL:[NSURL fileURLWithPath:@"/nonexistent/avf_gaps.mov"]
			options:@{ AVURLAssetShouldParseExternalSphericalTagsKey: @YES }];
		AVAssetPlaybackAssistant *pa = [AVAssetPlaybackAssistant assetPlaybackAssistantWithAsset:asset];
		EXPECT(pa != nil, "playback assistant");
		__block BOOL done = NO;
		__block NSArray *opts = nil;
		[pa loadPlaybackConfigurationOptionsWithCompletionHandler:^(NSArray *options) { opts = [options retain]; done = YES; }];
		NSDate *deadline = [NSDate dateWithTimeIntervalSinceNow:10];
		while (!done && [deadline timeIntervalSinceNow] > 0)
			[[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.05]];
		EXPECT(done && [opts count] == 0, "unreadable asset completes with no options");
	}
	printf(g_failures ? "FAILED\n" : "PASS\n");
	return g_failures ? 1 : 0;
}
