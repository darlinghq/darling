/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * The bundles of UIKit have a version that programs can compare with those of macOS: 9126 in macOS 26 (observed on
 * macOS 26.7.3), a larger one later, and the same in UIKit and UIKitCore.
 */
#import <UIKit/UIKit.h>
#include <stdio.h>

int main(void)
{
	@autoreleasepool {
		NSString *core = [[[NSBundle bundleForClass:[UIView class]] infoDictionary] objectForKey:@"CFBundleVersion"];
		NSBundle *umbrella = [NSBundle bundleWithPath:@"/System/iOSSupport/System/Library/Frameworks/UIKit.framework"];
		NSString *kit = [[umbrella infoDictionary] objectForKey:@"CFBundleVersion"];
		BOOL recent = [core intValue] >= 9126, same = core != nil && [core isEqualToString:kit];
		printf("%s UIKitCore's version is that of macOS 26 or later\n", recent ? "ok  " : "FAIL");
		printf("%s UIKit has the same version\n", same ? "ok  " : "FAIL");
		return recent && same ? 0 : 1;
	}
}
