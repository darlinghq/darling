// CFLAGS: -framework Foundation -framework Accessibility
//
// Accessibility settings notification names and preference getters (AXSettings.h).
// Notification string values and AXPrefersNonBlinkingTextInsertionIndicator() default are from
// a black-box probe on macOS 26.1 (public symbols, dlsym/NSLog); the other four getter defaults
// are from a public-API probe on macOS 26.7.3 (25G342). Prints OK, or the failures with a
// non-zero exit status.
#import <Accessibility/Accessibility.h>
#import <Foundation/Foundation.h>
#include <stdio.h>

static int failures;

#define CHECK(name, expected) do { \
	if (![name isEqualToString:expected]) { \
		printf("FAIL: " #name " is %s, expected %s\n", [name UTF8String], [expected UTF8String]); \
		failures++; \
	} \
} while (0)

#define CHECK_BOOL(expr, expected) do { \
	BOOL actual_ = (expr); \
	if (actual_ != (expected)) { \
		printf("FAIL: " #expr " is %d, expected %d\n", (int)actual_, (int)(expected)); \
		failures++; \
	} \
} while (0)

int main(void)
{
	@autoreleasepool {
		CHECK(AXAnimatedImagesEnabledDidChangeNotification, @"com.apple.accessibility.reduce.motion.autoplay.animated.images.status");
		CHECK(AXPrefersHorizontalTextLayoutDidChangeNotification, @"com.apple.accessibility.prefers.horizontal.text");
		CHECK(AXPrefersNonBlinkingTextInsertionIndicatorDidChangeNotification, @"com.apple.accessibility.non.blinking.cursor.status");
		CHECK(AXPrefersActionSliderAlternativeDidChangeNotification, @"com.apple.accessibility.prefer.action.slider.alternative.status");
		CHECK(AXShowBordersEnabledStatusDidChangeNotification, @"NSWorkspaceAccessibilityDisplayOptionsDidChangeNotification");
		CHECK_BOOL(AXAnimatedImagesEnabled(), YES);
		CHECK_BOOL(AXPrefersHorizontalTextLayout(), NO);
		CHECK_BOOL(AXPrefersNonBlinkingTextInsertionIndicator(), NO);
		CHECK_BOOL(AXPrefersActionSliderAlternative(), NO);
		CHECK_BOOL(AXShowBordersEnabled(), NO);
	}
	printf(failures ? "FAILED\n" : "OK\n");
	return failures ? 1 : 0;
}
