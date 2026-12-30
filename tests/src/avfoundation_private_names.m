#import <Foundation/Foundation.h>
#import <QuartzCore/CALayer.h>
#include <dlfcn.h>
#include <stdio.h>

int main(void)
{
	@autoreleasepool {
		const char *path = "/System/Library/Frameworks/AVFoundation.framework/Versions/A/AVFoundation";
		void *h = dlopen(path, RTLD_NOW | RTLD_FIRST);
		if (!h) {
			fprintf(stderr, "FAIL: dlopen %s: %s\n", path, dlerror());
			return 1;
		}

		int failures = 0;

		NSString **key = (NSString **)dlsym(h, "AVURLAssetOutOfBandMIMETypeKey");
		if (!key || !*key || ![*key isEqualToString:@"AVURLAssetOutOfBandMIMETypeKey"]) {
			fprintf(stderr, "FAIL: AVURLAssetOutOfBandMIMETypeKey missing or unexpected value\n");
			failures++;
		}
		NSString **overrideKey = (NSString **)dlsym(h, "AVURLAssetOverrideMIMETypeKey");
		if (!overrideKey || !*overrideKey || (key && *key && ![*key isEqualToString:*overrideKey])) {
			fprintf(stderr, "FAIL: AVURLAssetOutOfBandMIMETypeKey does not match AVURLAssetOverrideMIMETypeKey\n");
			failures++;
		}

#ifdef __OBJC2__
		if (!dlsym(h, "OBJC_CLASS_$_AVPlayerCaptionLayer")) {
			fprintf(stderr, "FAIL: missing OBJC_CLASS_$_AVPlayerCaptionLayer\n");
			failures++;
		}
#endif
		Class cls = NSClassFromString(@"AVPlayerCaptionLayer");
		if (!cls || ![cls isSubclassOfClass:[CALayer class]]) {
			fprintf(stderr, "FAIL: AVPlayerCaptionLayer is not a CALayer subclass\n");
			failures++;
		} else {
			id layer = [[cls alloc] init];
			if (!layer || ![layer isKindOfClass:[CALayer class]]) {
				fprintf(stderr, "FAIL: [[AVPlayerCaptionLayer alloc] init] failed\n");
				failures++;
			}
			[layer release];
		}

		if (failures != 0)
			return 1;
		printf("PASS: avfoundation_private_names\n");
		return 0;
	}
}
