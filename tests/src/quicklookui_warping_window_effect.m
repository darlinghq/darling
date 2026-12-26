// CFLAGS: -fno-objc-arc -framework Foundation -framework QuickLookUI
// Private QuickLookUI classes observed via black-box runtime probe p-quicklookui (09h) on macOS.
#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#include <stdio.h>

@interface QLWindowEffect : NSObject
@end

@interface QLAnimationWindowEffect : QLWindowEffect
@end

@interface QLWarpingWindowEffect : QLAnimationWindowEffect
@end

@interface TestWarpingWindowEffect : QLWarpingWindowEffect
@end

@implementation TestWarpingWindowEffect
@end

static int fail_count = 0;

static void expect_cond(int cond, const char *msg)
{
	if (!cond) {
		fprintf(stderr, "FAIL: %s\n", msg);
		fail_count++;
	}
}

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];

	Class warping = [QLWarpingWindowEffect class];
	Class anim = [QLAnimationWindowEffect class];
	Class base = [QLWindowEffect class];
	Class nsobj = [NSObject class];
	Class sub = [TestWarpingWindowEffect class];

	expect_cond(warping != Nil, "QLWarpingWindowEffect class exists");
	expect_cond(anim != Nil, "QLAnimationWindowEffect class exists");
	expect_cond(base != Nil, "QLWindowEffect class exists");
	expect_cond(warping == NSClassFromString(@"QLWarpingWindowEffect"), "strong QLWarpingWindowEffect matches runtime lookup");
	expect_cond(anim == NSClassFromString(@"QLAnimationWindowEffect"), "strong QLAnimationWindowEffect matches runtime lookup");
	expect_cond(base == NSClassFromString(@"QLWindowEffect"), "strong QLWindowEffect matches runtime lookup");

	expect_cond(class_getSuperclass(sub) == warping, "TestWarpingWindowEffect superclass is QLWarpingWindowEffect");
	expect_cond(class_getSuperclass(warping) == anim, "QLWarpingWindowEffect superclass is QLAnimationWindowEffect");
	expect_cond(class_getSuperclass(anim) == base, "QLAnimationWindowEffect superclass is QLWindowEffect");
	expect_cond(class_getSuperclass(base) == nsobj, "QLWindowEffect superclass is NSObject");

	expect_cond(![warping conformsToProtocol:@protocol(NSSecureCoding)], "QLWarpingWindowEffect does not conform to NSSecureCoding");
	expect_cond(![warping conformsToProtocol:@protocol(NSCopying)], "QLWarpingWindowEffect does not conform to NSCopying");

	Class classes[] = { base, anim, warping, sub };
	const char *names[] = { "QLWindowEffect", "QLAnimationWindowEffect", "QLWarpingWindowEffect", "TestWarpingWindowEffect" };
	for (size_t i = 0; i < 4; i++) {
		id obj = [[classes[i] alloc] init];
		if (obj == nil) {
			fprintf(stderr, "FAIL: %s alloc/init returned nil\n", names[i]);
			fail_count++;
		} else {
			if (![obj isKindOfClass:base]) {
				fprintf(stderr, "FAIL: %s isKindOfClass: QLWindowEffect\n", names[i]);
				fail_count++;
			}
			if (i >= 1 && ![obj isKindOfClass:anim]) {
				fprintf(stderr, "FAIL: %s isKindOfClass: QLAnimationWindowEffect\n", names[i]);
				fail_count++;
			}
			if (i >= 2 && ![obj isKindOfClass:warping]) {
				fprintf(stderr, "FAIL: %s isKindOfClass: QLWarpingWindowEffect\n", names[i]);
				fail_count++;
			}
			[obj release];
		}
	}

	[pool release];
	if (fail_count != 0) {
		fprintf(stderr, "FAILED (%d checks)\n", fail_count);
		return 1;
	}
	printf("OK\n");
	return 0;
}
