// CFLAGS: -framework Foundation -framework Accessibility
//
// Accessibility settings notification names (AXSettings.h). Values from a black-box probe on
// macOS 26.1 (public symbols, dlsym/NSLog). Prints OK, or the failures with a non-zero exit status.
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

int main(void)
{
	@autoreleasepool {
		CHECK(AXAnimatedImagesEnabledDidChangeNotification, @"com.apple.accessibility.reduce.motion.autoplay.animated.images.status");
		CHECK(AXPrefersHorizontalTextLayoutDidChangeNotification, @"com.apple.accessibility.prefers.horizontal.text");
		CHECK(AXPrefersNonBlinkingTextInsertionIndicatorDidChangeNotification, @"com.apple.accessibility.non.blinking.cursor.status");
		CHECK(AXPrefersActionSliderAlternativeDidChangeNotification, @"com.apple.accessibility.prefer.action.slider.alternative.status");
		CHECK(AXShowBordersEnabledStatusDidChangeNotification, @"NSWorkspaceAccessibilityDisplayOptionsDidChangeNotification");
		if (AXPrefersNonBlinkingTextInsertionIndicator()) {
			printf("FAIL: AXPrefersNonBlinkingTextInsertionIndicator() is YES, expected NO\n");
			failures++;
		}
	}
	printf(failures ? "FAILED\n" : "OK\n");
	return failures ? 1 : 0;
}
