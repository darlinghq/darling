// CFLAGS: -framework Foundation -framework CoreGraphics
/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/
/* Geometry and rounding functions that applications bind in UIKit without a public declaration, as on macOS 26.7.3.
 * Looked up at run time: UIKit is an iOSSupport framework. */
#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <objc/message.h>
#include <dlfcn.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct { CGFloat top, left, bottom, right; } Insets;

static int failures;

static void *find(const char *name)
{
	void *address = dlsym(RTLD_DEFAULT, name);
	if (address == NULL) {
		printf("FAIL: no %s\n", name);
		exit(1);
	}
	return address;
}

static void compare(int line, const CGFloat *got, const CGFloat *expected, int count)
{
	for (int i = 0; i < count; i++) {
		if (!(fabs(got[i] - expected[i]) < 1e-9)) {
			printf("FAIL line %d: value %d is %.10g, not %.10g\n", line, i, got[i], expected[i]);
			failures++;
		}
	}
}

/* Calls a function by name and compares the numbers it returns. */
#define CALL(type, name, types, ...) (((type (*) types)find(name))(__VA_ARGS__))
#define CHECK(call, ...) do { \
		__typeof__(call) got = call; \
		const CGFloat expected[] = {__VA_ARGS__}; \
		_Static_assert(sizeof(got) == sizeof(expected), "one number per field"); \
		compare(__LINE__, (const CGFloat *)&got, expected, sizeof(expected) / sizeof(CGFloat)); \
	} while (0)

#define ROUND(v, s) CALL(CGFloat, "UIRoundToScale", (CGFloat, CGFloat), v, s)
#define CEIL(v, s) CALL(CGFloat, "UICeilToScale", (CGFloat, CGFloat), v, s)
#define IN_VIEW(name, v) CALL(CGFloat, name, (CGFloat, id), v, view)
#define CENTER(name, r, b, s) CALL(CGRect, name, (CGRect, CGRect, CGFloat), r, b, s)
#define INSETS(name, a, b, e) CALL(Insets, name, (Insets, Insets, NSUInteger), a, b, e)
#define EDGES(e) CALL(NSString *, "_NSStringFromUIRectEdge", (NSUInteger), e)

int main(void)
{
	@autoreleasepool {
		if (!dlopen("/System/iOSSupport/System/Library/Frameworks/UIKit.framework/UIKit", RTLD_NOW | RTLD_GLOBAL)) {
			printf("FAIL: dlopen: %s\n", dlerror());
			return 1;
		}
		CHECK(ROUND(1.26, 1), 1);
		CHECK(ROUND(-2.5, 1), -3);
		CHECK(ROUND(0.25, 2), 0.5);
		CHECK(ROUND(-0.25, 2), -0.5);
		CHECK(ROUND(1.75, 3), 5 / 3.0);
		CHECK(CEIL(1.26, 1), 2);
		CHECK(CEIL(-1.26, 2), -1);
		CHECK(CEIL(1.0001, 3), 4 / 3.0);

		/* A scale of 0, and a view outside a window, use the main screen's scale. */
		id screen = ((id (*)(id, SEL))objc_msgSend)(NSClassFromString(@"UIScreen"), NSSelectorFromString(@"mainScreen"));
		id view = [[NSClassFromString(@"UIView") alloc] init];
		CGFloat scale = [[screen valueForKey:@"scale"] doubleValue];
		printf("the screen's scale is %g\n", scale);
		CHECK(ROUND(1.3, 0), round(1.3 * scale) / scale);
		CHECK(CEIL(1.3, 0), ceil(1.3 * scale) / scale);
		CHECK(CALL(CGFloat, "UIRoundToScreenScale", (CGFloat, id), 1.3, screen), round(1.3 * scale) / scale);
		CHECK(CALL(CGFloat, "UIRoundToScreenScale", (CGFloat, id), 1.3, nil), round(1.3 * scale) / scale);
		CHECK(IN_VIEW("UIRoundToViewScale", 1.3), round(1.3 * scale) / scale);
		CHECK(IN_VIEW("UICeilToViewScale", 1.3), ceil(1.3 * scale) / scale);
		CHECK(IN_VIEW("UIFloorToViewScale", 1.8), floor(1.8 * scale) / scale);
		CHECK(CALL(CGPoint, "UIPointRoundToViewScale", (CGPoint, id), CGPointMake(1.3, 2.8), view),
			round(1.3 * scale) / scale, round(2.8 * scale) / scale);
		/* The edges are rounded: rounding the size gives another result at scales 1 and 2. */
		CGFloat x = round(1.26 * scale) / scale, y = round(2.74 * scale) / scale;
		CHECK(CALL(CGRect, "UIRectRoundToViewScale", (CGRect, id), CGRectMake(1.26, 2.74, 3.3, 4.6), view),
			x, y, round(4.56 * scale) / scale - x, round(7.34 * scale) / scale - y);

		CGRect rect = CGRectMake(3.3, 4.4, 5.3, 7.7), bounds = CGRectMake(10.1, 20.2, 100.5, 50.9);
		CGRect negative = CGRectMake(-60, -70, 10, 21);
		CHECK(CENTER("UIRectCenteredXInRectScale", rect, bounds, 1), 58, 4.4, 5.3, 7.7);
		CHECK(CENTER("UIRectCenteredXInRectScale", rect, bounds, 3), 173 / 3.0, 4.4, 5.3, 7.7);
		CHECK(CENTER("UIRectCenteredYInRectScale", rect, bounds, 3), 3.3, 125 / 3.0, 5.3, 7.7);
		CHECK(CENTER("UIRectCenteredIntegralRectScale", rect, negative, 2), -57.5, -63.5, 5.3, 7.7);
		/* As with scale 1; scale 2 would give 41.5. */
		CHECK(CALL(CGRect, "UIRectCenteredYInRect", (CGRect, CGRect), CGRectMake(0, 0, 5, 7), CGRectMake(10, 20, 100, 50)),
			0, 42, 5, 7);
		CHECK(CALL(CGRect, "UIRectCenteredIntegralRect", (CGRect, CGRect), rect, bounds), 58, 42, 5.3, 7.7);
		CHECK(CALL(CGPoint, "UIRectGetCenter", (CGRect), CGRectMake(10, 20, 100, 50)), 60, 45);
		CHECK(CALL(CGFloat, "UIDistanceBetweenPoints", (CGPoint, CGPoint), CGPointMake(1, 1), CGPointMake(4, 5)), 5);

		/* Top, right, bottom, left. */
		CHECK(CALL(CGRect, "UIRectInset", (CGRect, CGFloat, CGFloat, CGFloat, CGFloat), CGRectMake(10, 20, 100, 50), 1, 2, 3, 4),
			14, 21, 94, 46);
		CHECK(CALL(CGRect, "UIRectInset", (CGRect, CGFloat, CGFloat, CGFloat, CGFloat), CGRectMake(0, 0, 4, 4), 5, 6, 7, 8),
			8, 5, -10, -8);

		const Insets a = {1, 2, 3, 4}, b = {10, 20, 30, 40};
		CHECK(INSETS("UIEdgeInsetsAdd", a, b, 15), 11, 22, 33, 44);
		CHECK(INSETS("UIEdgeInsetsAdd", a, b, 1), 11, 2, 3, 4);
		CHECK(INSETS("UIEdgeInsetsSubtract", b, a, 2), 10, 18, 30, 40);
		CHECK(INSETS("UIEdgeInsetsSubtract", b, a, 8), 10, 20, 30, 36);
		CHECK(INSETS("UIEdgeInsetsReplace", a, b, 4), 1, 2, 30, 4);
		CHECK(INSETS("UIEdgeInsetsReplace", a, b, 0), 1, 2, 3, 4);
		CHECK(CALL(Insets, "UIEdgeInsetsMakeWithEdges", (CGFloat, NSUInteger), 9, 10), 0, 9, 0, 9);

		NSString *edges = [@[EDGES(0), EDGES(15), EDGES(3), EDGES(14), EDGES(16)] componentsJoinedByString:@", "];
		if (![edges isEqualToString:@"none, all, top | left, left | bottom | right, "]) {
			printf("FAIL: the edges are %s\n", [edges UTF8String]);
			failures++;
		}
	}
	printf(failures == 0 ? "PASS\n" : "%d checks failed\n", failures);
	return failures != 0;
}
