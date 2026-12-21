// CFLAGS: -framework Foundation -framework MediaPlayer
//
// MPNowPlayingInfoPropertyCurrentPlaybackDate, a now-playing info key. Its value is the symbol name
// (values from a black-box probe on macOS 26.1: public symbols, dlsym/NSLog). Prints OK or the failures.
#import <Foundation/Foundation.h>
#import <MediaPlayer/MediaPlayer.h>
#include <stdio.h>

int main(void)
{
	int failures = 0;

	@autoreleasepool {
		if (![MPNowPlayingInfoPropertyCurrentPlaybackDate isEqualToString:@"MPNowPlayingInfoPropertyCurrentPlaybackDate"]) {
			printf("FAIL: MPNowPlayingInfoPropertyCurrentPlaybackDate is %s\n", [MPNowPlayingInfoPropertyCurrentPlaybackDate UTF8String]);
			failures++;
		}
	}
	printf(failures ? "FAILED\n" : "OK\n");
	return failures ? 1 : 0;
}
