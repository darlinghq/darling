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
/* Functions and constants that applications bind in UIKit without a public declaration, as on macOS 26.7.3.  Looked up
 * at run time: UIKit is an iOSSupport framework. */
#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <objc/message.h>
#import <objc/runtime.h>
#include <dlfcn.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int failures;
#define CHECK(condition) do { if (!(condition)) { printf("FAIL line %d: %s\n", __LINE__, #condition); failures++; } } while (0)

static void *find(const char *name)
{
	void *address = dlsym(RTLD_DEFAULT, name);
	if (address == NULL) {
		printf("FAIL: no %s\n", name);
		exit(1);
	}
	return address;
}

#define CALL(type, name, types, ...) (((type (*) types)find(name))(__VA_ARGS__))
#define NEAR(a, b) (fabs((a) - (b)) < 1e-4)

static NSString *language(NSString *mode) { return CALL(NSString *, "UIKeyboardInputModeGetBaseLanguage", (id), mode); }

static BOOL fits(CGSize size, CGSize target, CGFloat scale)
{
	CGAffineTransform t = CALL(CGAffineTransform, "_UIScaleTransformForAspectFitOfSizeInTargetSize", (CGSize, CGSize),
		size, target);
	return NEAR(t.a, scale) && NEAR(t.d, scale) && t.b == 0 && t.c == 0 && t.tx == 0 && t.ty == 0;
}

static CGFloat tableRadius(NSInteger idiom)
{
	id traits = ((id (*)(id, SEL, NSInteger))objc_msgSend)(NSClassFromString(@"UITraitCollection"),
		NSSelectorFromString(@"traitCollectionWithUserInterfaceIdiom:"), idiom);
	return CALL(CGFloat, "_UITableViewDefaultSectionCornerRadiusForTraitCollection", (id), traits);
}

enum { PIXELS = 4 };
typedef struct { uint32_t pixels[PIXELS]; } Row;
typedef struct { CGFloat top, left, bottom, right; } UIEdges;

/* Fills translucent and opaque colours with a translucent one, by operation or by blend mode. */
static Row fill(int operation, int mode)
{
	Row row = {{0xff3060c0, 0x80402010, 0xc0109030, 0x40302040}};
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(row.pixels, PIXELS, 1, 8, sizeof(row), space, kCGImageAlphaPremultipliedLast);
	CGRect rect = CGRectMake(0, 0, PIXELS, 1);
	CGContextSetRGBFillColor(context, 0.8, 0.3, 0.55, 0.6);
	if (operation >= 0) {
		CALL(void, "UIGraphicsPushContext", (CGContextRef), context);
		CALL(void, "UIRectFillUsingOperation", (CGRect, int), rect, operation);
		CALL(void, "UIGraphicsPopContext", (void));
	} else {
		CGContextSetBlendMode(context, (CGBlendMode)mode);
		CGContextFillRect(context, rect);
	}
	CGContextRelease(context);
	CGColorSpaceRelease(space);
	return row;
}

/* Each operation is one blend mode.  A mode with the same result as another proves nothing, so those are printed. */
static void checkFillOperations(void)
{
	static const int modes[] = {16, 17, 0, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12,
	                            13, 14, 15, 0};
	for (int operation = 0; operation < (int)(sizeof(modes) / sizeof(modes[0])); operation++) {
		Row got = fill(operation, 0), expected = fill(-1, modes[operation]);
		if (memcmp(&got, &expected, sizeof(got)) != 0) {
			printf("FAIL: operation %d is not blend mode %d\n", operation, modes[operation]);
			failures++;
		}
		for (int other = 0; other < 28; other++) {
			Row same = fill(-1, other);
			if (other != modes[operation] && memcmp(&got, &same, sizeof(got)) == 0)
				printf("operation %d also matches blend mode %d\n", operation, other);
		}
	}
}

static CGFloat topInset(UIEdges insets)
{
	static Class view;
	if (view == Nil) {
		view = objc_allocateClassPair(NSClassFromString(@"UIView"), "InsetView", 0);
		class_addMethod(view, NSSelectorFromString(@"safeAreaInsets"),
			imp_implementationWithBlock(^UIEdges(id self) {
				return *(UIEdges *)[objc_getAssociatedObject(self, "insets") bytes];
			}), "{UIEdgeInsets=dddd}@:");
		objc_registerClassPair(view);
	}
	id object = [[view alloc] init];
	objc_setAssociatedObject(object, "insets", [NSData dataWithBytes:&insets length:sizeof(insets)],
		OBJC_ASSOCIATION_RETAIN);
	return CALL(CGFloat, "_UISheetMinimumTopInset", (id), object);
}

@interface Target : NSObject {
	@public
	id saved;
	NSError *error;
	void *context;
	BOOL onMainThread;
}
@end

@implementation Target
- (void)data:(id)data didFinishSavingWithError:(NSError *)anError contextInfo:(void *)info
{
	saved = data;
	error = anError;
	context = info;
	onMainThread = [NSThread isMainThread];
}
@end

static NSArray *pictures(void)
{
	NSString *folder = [NSHomeDirectory() stringByAppendingPathComponent:@"Pictures"];
	NSMutableArray *found = [NSMutableArray array];
	for (NSString *name in [[NSFileManager defaultManager] contentsOfDirectoryAtPath:folder error:NULL])
		if ([name hasPrefix:@"Saved "])
			[found addObject:[folder stringByAppendingPathComponent:name]];
	return found;
}

/* Saves data and checks the completion.  An extension means that it is an image. */
static void checkSave(NSString *base64, NSString *extension)
{
	NSData *data = base64 != nil ? [[NSData alloc] initWithBase64EncodedString:base64 options:0] : nil;
	NSArray *before = pictures();
	Target *target = [[Target alloc] init];
	int info;
	CALL(void, "UIImageDataWriteToSavedPhotosAlbum", (id, id, SEL, void *), data, target,
		@selector(data:didFinishSavingWithError:contextInfo:), &info);
	CHECK(target->context == NULL);
	NSDate *limit = [NSDate dateWithTimeIntervalSinceNow:10];
	while (target->context == NULL && [limit timeIntervalSinceNow] > 0)
		[[NSRunLoop mainRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.05]];
	CHECK(target->context == &info && target->saved == data && target->onMainThread);
	CHECK((target->error == nil) == (extension != nil));
	NSMutableArray *added = [pictures() mutableCopy];
	[added removeObjectsInArray:before];
	int found = 0;
	for (NSString *path in added) {
		if (data == nil || ![[NSData dataWithContentsOfFile:path] isEqual:data])
			continue;
		found++;
		CHECK([[path pathExtension] isEqualToString:extension]);
		[[NSFileManager defaultManager] removeItemAtPath:path error:NULL];
	}
	CHECK(found == (extension != nil));
}

/* On Darling only: macOS would add the images to the user's photos. */
static void checkSavingImageData(void)
{
	if (access("/Volumes/SystemRoot", F_OK) != 0) {
		printf("not Darling: saving image data is not tested\n");
		return;
	}
	checkSave(@"R0lGODlhAQABAIAAAAAAAP///yH5BAEAAAAALAAAAAABAAEAAAIBRAA7", @"gif");
	checkSave(@"iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAIAAACQd1PeAAAADElEQVR42mP4z8AAAAMBAQD3A0FDAAAAAElFTkSuQmCC",
		@"png");
	checkSave(@"bm8gaW1hZ2U=", nil);
	checkSave(@"", nil);
	checkSave(nil, nil);
	CALL(void, "UIImageDataWriteToSavedPhotosAlbum", (id, id, SEL, void *), nil, nil, NULL, NULL);
}

int main(void)
{
	@autoreleasepool {
		if (!dlopen("/System/iOSSupport/System/Library/Frameworks/UIKit.framework/UIKit", RTLD_NOW | RTLD_GLOBAL)) {
			printf("FAIL: dlopen: %s\n", dlerror());
			return 1;
		}
		CHECK(*(const CGFloat *)find("_UISheetCornerRadius") == 8);
		CHECK(*(const CGFloat *)find("_UICollectionListLayoutUnavailable") == -1000);

		/* YES on macOS 26; NO in Darling, which does not have these features. */
		printf("_UISolariumEnabled is %d, _UIEnhancedMainMenuEnabled is %d\n", CALL(BOOL, "_UISolariumEnabled", (void)),
			CALL(BOOL, "_UIEnhancedMainMenuEnabled", (void)));
		CHECK(!CALL(BOOL, "_UIApplicationIsExtension", (void)));
		CHECK(!CALL(BOOL, "_UIAccessibilityFullKeyboardAccessEnabled", (void)));
		CHECK(CALL(float, "UIAnimationDragCoefficient", (void)) == 1);
		CHECK(CALL(CGFloat, "UIInterfaceGetContentDisabledAlpha", (void)) == 0.4);
		id root = CALL(id, "UISystemRootDirectory", (void));
		CHECK([root isKindOfClass:[NSString class]] && [root isEqual:@"/"]);
		CHECK(CALL(id, "UIITunesStoreResolvedURLForHTTPURL", (id), [NSURL URLWithString:@"https://example.com/a"]) == nil);

		NSString *large = @"UICTContentSizeCategoryL", *small = @"UICTContentSizeCategoryXS";
		NSString *accessibility = @"UICTContentSizeCategoryAccessibilityM";
		const char *compare = "_UIContentSizeCategoryCompareToContentSizeCategory";
		CHECK(CALL(NSInteger, compare, (id, id), large, small) == 1);
		CHECK(CALL(NSInteger, compare, (id, id), large, accessibility) == -1);
		CHECK(CALL(NSInteger, compare, (id, id), large, large) == 0);
		CHECK(CALL(BOOL, "_UIContentSizeCategoryIsAccessibilityContentSizeCategory", (id), accessibility));
		CHECK(!CALL(BOOL, "_UIContentSizeCategoryIsAccessibilityContentSizeCategory", (id), large));

		CHECK([language(@"en_US@sw=QWERTY;hw=US") isEqualToString:@"en"]);
		CHECK([language(@"zh-Hant") isEqualToString:@"zh"] && [language(@"emoji@sw=Emoji") isEqualToString:@"emoji"]);
		CHECK([language(@"EN_us") isEqualToString:@"en"] && language(@"") == nil && language(nil) == nil);

		CHECK(fits(CGSizeMake(10, 20), CGSizeMake(200, 50), 2.5));
		CHECK(fits(CGSizeMake(1, 1), CGSizeMake(5000, 5000), 5000));
		CHECK(fits(CGSizeMake(10, 20), CGSizeMake(0, 100), 0.01));
		CHECK(fits(CGSizeMake(0, 20), CGSizeMake(10, 10), 1));

		/* Phone, pad, CarPlay, Mac, Vision. */
		CHECK(tableRadius(0) == 26 && tableRadius(1) == 26 && tableRadius(3) == 10 && tableRadius(6) == 16);
		CHECK(NEAR(tableRadius(5), 15.5844));

		checkFillOperations();

		CHECK(CALL(CGFloat, "_UISheetMinimumTopInset", (id), nil) == 20);
		CHECK(topInset((UIEdges){0, 7, 34, 5}) == 20 && topInset((UIEdges){47, 0, 0, 0}) == 67);
		CHECK(CALL(id, "_UICreateScreenUIImage", (void)) == nil);
		CALL(void, "UIKeyboardForceOrderOutAutomaticAnimated", (BOOL), NO);
		checkSavingImageData();
	}
	printf(failures == 0 ? "PASS\n" : "%d checks failed\n", failures);
	return failures != 0;
}
