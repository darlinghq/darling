// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Private -[NSString _legacy_sizeWithFont:] method:
// selector registration, NSMutableString inheritance, encoding, parity with
// -[NSString sizeWithFont:], monotonicity across font/string sizes, empty
// string, and nil font safety.

#import <UIKit/UIKit.h>
#include <dlfcn.h>
#include <math.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

@interface NSString (TestLegacySizeWithFont)
- (CGSize)_legacy_sizeWithFont:(nullable UIFont *)font;
@end

static int failures = 0;

static void expect(int cond, const char *what)
{
	printf("%s: %s\n", cond ? "ok" : "FAIL", what);
	if (!cond) failures++;
}

int main(void)
{
	@autoreleasepool {
		SEL sel = @selector(_legacy_sizeWithFont:);
		expect([NSString instancesRespondToSelector:sel], "NSString responds to _legacy_sizeWithFont:");
		expect([NSMutableString instancesRespondToSelector:sel], "NSMutableString inherits _legacy_sizeWithFont:");

		Method m = class_getInstanceMethod([NSString class], sel);
		expect(m != NULL, "instance method registered");
		if (m) {
			char ret[64] = {0};
			method_getReturnType(m, ret, sizeof(ret));
			expect(strcmp(ret, @encode(CGSize)) == 0, "returns CGSize");
			expect(method_getNumberOfArguments(m) == 3, "takes 1 explicit arg");

			Method ref = class_getInstanceMethod([NSString class], @selector(sizeWithFont:));
			Dl_info mInfo = {0}, refInfo = {0};
			expect(ref != NULL
				&& dladdr((const void *)method_getImplementation(m), &mInfo) != 0
				&& dladdr((const void *)method_getImplementation(ref), &refInfo) != 0
				&& mInfo.dli_fbase == refInfo.dli_fbase,
				"_legacy_sizeWithFont: IMP originates in same image as sizeWithFont:");
		}

		if ([NSString instancesRespondToSelector:sel]) {
			UIFont *font12 = [UIFont systemFontOfSize:12];
			UIFont *font17 = [UIFont systemFontOfSize:17];
			UIFont *font34 = [UIFont systemFontOfSize:34];

			CGSize helloLegacy = [@"Hello" _legacy_sizeWithFont:font17];
			CGSize helloDirect = [@"Hello" sizeWithFont:font17];
			expect(helloLegacy.width > 0 && helloLegacy.height > 0, "non-empty string has positive size");
			expect(helloLegacy.width == ceil(helloLegacy.width) && helloLegacy.height == ceil(helloLegacy.height),
				"dimensions are integer-ceiled");
			expect(helloLegacy.width == helloDirect.width && helloLegacy.height == helloDirect.height,
				"matches sizeWithFont: for constant NSString");

			CGSize small = [@"Hello" _legacy_sizeWithFont:font12];
			CGSize large = [@"Hello" _legacy_sizeWithFont:font34];
			expect(large.width > small.width && large.height > small.height,
				"larger font yields strictly larger width and height");

			CGSize longer = [@"Hello World" _legacy_sizeWithFont:font17];
			expect(longer.width > helloLegacy.width, "longer string yields strictly larger width");

			NSMutableString *mut = [NSMutableString stringWithString:@"Hello"];
			CGSize mutSize = [mut _legacy_sizeWithFont:font17];
			expect(mutSize.width == helloLegacy.width && mutSize.height == helloLegacy.height,
				"NSMutableString matches NSString size");

			CFStringRef cfStr = CFStringCreateWithCString(kCFAllocatorDefault, "Hello", kCFStringEncodingUTF8);
			expect(cfStr != NULL, "CFStringCreateWithCString succeeds");
			if (cfStr != NULL) {
				CGSize cfSize = [(__bridge NSString *)cfStr _legacy_sizeWithFont:font17];
				CFRelease(cfStr);
				expect(cfSize.width == helloLegacy.width && cfSize.height == helloLegacy.height,
					"toll-free bridged CFString matches NSString size");
			}

			CGSize emptyLegacy = [@"" _legacy_sizeWithFont:font17];
			CGSize emptyDirect = [@"" sizeWithFont:font17];
			expect(emptyLegacy.width == 0 && emptyLegacy.height == emptyDirect.height,
				"empty string has zero width and matches sizeWithFont:");

			CGSize nilFont = [@"Hello" _legacy_sizeWithFont:nil];
			expect(nilFont.width == 0 && nilFont.height == 0, "nil font returns CGSizeZero");
			id noFont = nil;
			CGSize nilDirect = [@"Hello" sizeWithFont:noFont];
			expect(nilDirect.width == 0 && nilDirect.height == 0, "sizeWithFont:nil returns CGSizeZero");
		}

		printf("%s\n", failures == 0 ? "PASS" : "FAILED");
		fflush(stdout);
		return failures == 0 ? 0 : 1;
	}
}
