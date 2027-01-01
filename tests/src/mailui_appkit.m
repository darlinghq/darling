// CFLAGS: -fno-objc-arc -framework AppKit -framework Foundation
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/*
 * What MailUI adds to AppKit's classes. The same source passes with Apple's
 * framework: the expectations are public fonts, images and constraints, and
 * color components observed there (macOS 26).
 */

#import <AppKit/AppKit.h>
#import <objc/runtime.h>
#include <dlfcn.h>
#include <math.h>
#include <stdio.h>

@interface NSFont (MailUIAdditions)
+ (NSFont *)mailboxListFont;
+ (NSFont *)messageListFont;
+ (NSFont *)messageListSenderFont;
+ (NSFont *)messageListColumnFont;
+ (NSFont *)messageListColumnFontBold;
+ (NSFont *)messageListInstantAnswerButtonFont;
@end

@interface NSColor (MailUIAdditions)
+ (NSColor *)mailTertiaryLabelVibrantColor;
@end

@interface NSImage (MailUIAdditions)
+ (NSImage *)mf_imageWithSystemSymbolName:(NSString *)name;
+ (NSImage *)mf_imageWithSystemSymbolName:(NSString *)name
	hintScale:(NSInteger)scale hintFont:(NSFont *)font;
@end

@interface NSView (MailUIAdditions)
- (void)mf_pinToView:(NSView *)view;
@end

static int failures;

#define CHECK(condition) do { \
	if (!(condition)) { \
		printf("FAIL line %d: %s\n", __LINE__, #condition); \
		failures++; \
	} \
} while (0)

static void testFonts(void)
{
	NSFontManager *manager = [NSFontManager sharedFontManager];
	NSFont *small = [NSFont preferredFontForTextStyle:NSFontTextStyleSubheadline options:@{}];
	NSFont *body = [NSFont preferredFontForTextStyle:NSFontTextStyleBody options:@{}];
	NSFont *boldSmall = [manager convertFont:small toHaveTrait:NSBoldFontMask];
	NSFont *boldBody = [manager convertFont:body toHaveTrait:NSBoldFontMask];

	CHECK([[NSFont mailboxListFont] isEqual:boldSmall]);
	CHECK([[NSFont messageListFont] isEqual:small]);
	CHECK([[NSFont messageListColumnFont] isEqual:body]);
	CHECK([[NSFont messageListColumnFontBold] isEqual:boldBody]);
	CHECK([[NSFont messageListInstantAnswerButtonFont]
		isEqual:[NSFont systemFontOfSize:[NSFont systemFontSize]]]);

	NSFont *sender = [NSFont messageListSenderFont];
	CHECK([sender pointSize] == [boldBody pointSize]);
	CHECK(([manager traitsOfFont:sender] & NSBoldFontMask) != 0);
}

static void testColor(void)
{
	const struct { NSAppearanceName name; CGFloat white, alpha; } expected[] = {
		{ NSAppearanceNameAqua, 0, 0.498 },
		{ NSAppearanceNameDarkAqua, 1, 0.599 },
		{ NSAppearanceNameVibrantLight, 0.502, 1 },
		{ NSAppearanceNameVibrantDark, 0.549, 1 },
	};
	NSColor *color = [NSColor mailTertiaryLabelVibrantColor];

	for (int i = 0; i < 4; i++) {
		__block CGFloat red = -1, green = -1, blue = -1, alpha = -1;
		[[NSAppearance appearanceNamed:expected[i].name] performAsCurrentDrawingAppearance:^{
			NSColor *srgb = [color colorUsingColorSpace:[NSColorSpace sRGBColorSpace]];
			red = [srgb redComponent];
			green = [srgb greenComponent];
			blue = [srgb blueComponent];
			alpha = [srgb alphaComponent];
		}];
		CHECK(fabs(red - expected[i].white) < 0.01);
		CHECK(fabs(green - expected[i].white) < 0.01);
		CHECK(fabs(blue - expected[i].white) < 0.01);
		CHECK(fabs(alpha - expected[i].alpha) < 0.01);
	}
}

static void checkImage(NSImage *image, NSImage *expected)
{
	CHECK(image != nil);
	CHECK([image isTemplate]);
	CHECK(NSEqualSizes([image size], [expected size]));
	CHECK([[image symbolConfiguration] isEqual:[expected symbolConfiguration]]);
}

static void testImages(void)
{
	NSImage *plain = [NSImage imageWithSystemSymbolName:@"envelope" accessibilityDescription:nil];
	checkImage([NSImage mf_imageWithSystemSymbolName:@"envelope"], plain);
	CHECK([NSImage mf_imageWithSystemSymbolName:nil] == nil);
	checkImage([NSImage mf_imageWithSystemSymbolName:@"envelope" hintScale:-1 hintFont:nil], plain);

	NSFont *fonts[] = { [NSFont systemFontOfSize:26], [NSFont boldSystemFontOfSize:13] };
	const NSInteger scales[] = { -1, NSImageSymbolScaleSmall, NSImageSymbolScaleMedium,
		NSImageSymbolScaleLarge };
	for (int i = 0; i < 4; i++) {
		NSInteger scale = scales[i];
		NSImage *image;
		if (scale != -1) {
			image = [NSImage mf_imageWithSystemSymbolName:@"envelope"
				hintScale:scale hintFont:nil];
			checkImage(image, [plain imageWithSymbolConfiguration:
				[NSImageSymbolConfiguration configurationWithScale:scale]]);
		}
		for (int j = 0; j < 2; j++) {
			NSFontDescriptor *descriptor = [fonts[j] fontDescriptor];
			NSFontWeight weight = [[[descriptor objectForKey:NSFontTraitsAttribute]
				objectForKey:NSFontWeightTrait] doubleValue];
			// AppKit ends the process for a scale of 0, so -1 leaves it out.
			NSImageSymbolConfiguration *configuration = scale == -1 ?
				[NSImageSymbolConfiguration
					configurationWithPointSize:[fonts[j] pointSize] weight:weight] :
				[NSImageSymbolConfiguration
					configurationWithPointSize:[fonts[j] pointSize] weight:weight scale:scale];
			NSImage *expected = [plain imageWithSymbolConfiguration:configuration];
			image = [NSImage mf_imageWithSystemSymbolName:@"envelope"
				hintScale:scale hintFont:fonts[j]];
			checkImage(image, expected);
		}
	}
}

static int constraintCount(NSView *owner, NSView *view, NSView *other, NSLayoutAttribute attribute)
{
	int count = 0;
	for (NSLayoutConstraint *c in [owner constraints])
		if ([c firstItem] == view && [c secondItem] == other &&
		    [c firstAttribute] == attribute && [c secondAttribute] == attribute &&
		    [c relation] == NSLayoutRelationEqual && [c multiplier] == 1 &&
		    [c constant] == 0 && [c priority] == NSLayoutPriorityRequired && [c isActive])
			count++;
	return count;
}

static NSView *newView(void)
{
	return [[[NSView alloc] initWithFrame:NSMakeRect(0, 0, 30, 20)] autorelease];
}

static void checkPinned(NSView *owner, NSView *view, NSView *other)
{
	[view mf_pinToView:other];
	CHECK([[owner constraints] count] == 4);
	CHECK(constraintCount(owner, view, other, NSLayoutAttributeTop) == 1);
	CHECK(constraintCount(owner, view, other, NSLayoutAttributeLeading) == 1);
	CHECK(constraintCount(owner, view, other, NSLayoutAttributeBottom) == 1);
	CHECK(constraintCount(owner, view, other, NSLayoutAttributeTrailing) == 1);
	CHECK([view translatesAutoresizingMaskIntoConstraints]);
	CHECK([other translatesAutoresizingMaskIntoConstraints]);
}

static NSString *pinException(NSView *view, NSView *other)
{
	@try {
		[view mf_pinToView:other];
	} @catch (NSException *exception) {
		return [exception name];
	}
	return nil;
}

static void testPin(void)
{
	Method method = class_getInstanceMethod([NSView class], @selector(mf_pinToView:));
	char type[8] = "";
	method_getReturnType(method, type, sizeof(type));
	CHECK(type[0] == 'v');

	NSView *parent = newView(), *child = newView();
	[parent addSubview:child];
	checkPinned(parent, child, parent);

	parent = newView();
	child = newView();
	[parent addSubview:child];
	checkPinned(parent, parent, child);

	NSView *sibling = newView();
	parent = newView();
	child = newView();
	[parent addSubview:child];
	[parent addSubview:sibling];
	checkPinned(parent, child, sibling);

	CHECK([pinException(newView(), newView()) isEqualToString:NSGenericException]);
	CHECK([pinException(child, nil) isEqualToString:NSInvalidArgumentException]);
}

int main(void)
{
	// A crash keeps the lines printed before it.
	setvbuf(stdout, NULL, _IONBF, 0);
	@autoreleasepool {
		if (dlopen("/System/Library/PrivateFrameworks/MailUI.framework/MailUI", RTLD_NOW) == NULL) {
			printf("FAIL: cannot load MailUI: %s\n", dlerror());
			return 1;
		}
		testFonts();
		testColor();
		testImages();
		testPin();
		printf(failures ? "%d failures\n" : "PASS\n", failures);
	}
	return failures != 0;
}
