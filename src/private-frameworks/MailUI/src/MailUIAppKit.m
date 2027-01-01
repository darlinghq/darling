/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/*
 * What MailUI adds to AppKit's classes. The font, vibrant color, image and
 * layout additions were observed on macOS 26 through respondsToSelector:,
 * type encodings and calls (Tier 2, black-box; tested in mailui_appkit.m).
 * quotingColorList and cssColorString are clean-room GUESS implementations
 * tested in tests/src/mailui.m.
 */

#import <AppKit/AppKit.h>
#include <math.h>
#include <stdio.h>

#if __has_feature(objc_arc)
#error "MailUIAppKit.m must be compiled with MRC (-fno-objc-arc)"
#endif

static NSFont *_darlingTextFont(NSFontTextStyle style)
{
	return [NSFont preferredFontForTextStyle:style options:@{}];
}

static NSFont *_darlingBoldTextFont(NSFontTextStyle style)
{
	return [[NSFontManager sharedFontManager] convertFont:_darlingTextFont(style)
		toHaveTrait:NSBoldFontMask];
}

@implementation NSFont (MailUIDarling)

+ (NSFont *)mailboxListFont
{
	return _darlingBoldTextFont(NSFontTextStyleSubheadline);
}

+ (NSFont *)messageListFont
{
	return _darlingTextFont(NSFontTextStyleSubheadline);
}

+ (NSFont *)messageListSenderFont
{
	// GUESS: Apple's font has this size, weight and traits, but compares
	// equal to no public font that was tried.
	return _darlingBoldTextFont(NSFontTextStyleBody);
}

+ (NSFont *)messageListColumnFont
{
	return _darlingTextFont(NSFontTextStyleBody);
}

+ (NSFont *)messageListColumnFontBold
{
	return _darlingBoldTextFont(NSFontTextStyleBody);
}

+ (NSFont *)messageListInstantAnswerButtonFont
{
	return [NSFont systemFontOfSize:[NSFont systemFontSize]];
}

@end

@implementation NSColor (MailUIDarling)

+ (NSColor *)mailTertiaryLabelVibrantColor
{
	// QUIRK: despite its name the color is not tertiaryLabelColor. These are
	// its sRGB components (Tier 2 (black-box), macOS 26, mailui_appkit).
	return [NSColor colorWithName:@"mailTertiaryLabelVibrantColor"
		dynamicProvider:^NSColor *(NSAppearance *appearance) {
			NSAppearanceName match = [appearance bestMatchFromAppearancesWithNames:@[
				NSAppearanceNameAqua, NSAppearanceNameDarkAqua,
				NSAppearanceNameVibrantLight, NSAppearanceNameVibrantDark]];
			CGFloat white = 0, alpha = 0.498;
			if ([match isEqualToString:NSAppearanceNameDarkAqua]) {
				white = 1;
				alpha = 0.599;
			} else if ([match isEqualToString:NSAppearanceNameVibrantLight]) {
				white = 0.502;
				alpha = 1;
			} else if ([match isEqualToString:NSAppearanceNameVibrantDark]) {
				white = 0.549;
				alpha = 1;
			}
			return [NSColor colorWithSRGBRed:white green:white blue:white alpha:alpha];
		}];
}

+ (NSArray<NSColor *> *)quotingColorList
{
	// Three quoting levels matching MailCore's kQuotingColorListExpectedCount (3).
	return @[
		[NSColor colorWithSRGBRed:0.0 green:0.4 blue:0.8 alpha:1.0],
		[NSColor colorWithSRGBRed:0.0 green:0.55 blue:0.2 alpha:1.0],
		[NSColor colorWithSRGBRed:0.75 green:0.1 blue:0.1 alpha:1.0],
	];
}

static CGFloat _darlingClampUnit(CGFloat v)
{
	if (!(v > 0.0)) return 0.0;
	if (v > 1.0) return 1.0;
	return v;
}

- (NSString *)cssColorString
{
	NSColor *srgb = [self colorUsingColorSpace:[NSColorSpace sRGBColorSpace]];
	if (srgb == nil) {
		srgb = [self colorUsingColorSpaceName:NSCalibratedRGBColorSpace];
	}
	if (srgb == nil) {
		return @"rgb(0, 0, 0)";
	}
	CGFloat r = 0.0, g = 0.0, b = 0.0, a = 1.0;
	[srgb getRed:&r green:&g blue:&b alpha:&a];
	int ri = (int)lround((double)_darlingClampUnit(r) * 255.0);
	int gi = (int)lround((double)_darlingClampUnit(g) * 255.0);
	int bi = (int)lround((double)_darlingClampUnit(b) * 255.0);
	int ai = (int)lround((double)_darlingClampUnit(a) * 1000.0);
	if (ai >= 1000) {
		return [NSString stringWithFormat:@"rgb(%d, %d, %d)", ri, gi, bi];
	}
	if (ai <= 0) {
		return [NSString stringWithFormat:@"rgba(%d, %d, %d, 0)", ri, gi, bi];
	}
	char frac[4];
	snprintf(frac, sizeof(frac), "%03d", ai);
	size_t n = 3;
	while (n > 1 && frac[n - 1] == '0') --n;
	frac[n] = '\0';
	return [NSString stringWithFormat:@"rgba(%d, %d, %d, 0.%s)", ri, gi, bi, frac];
}

- (NSString *)cssColorStringForAppearance:(NSAppearance *)appearance
{
	if (appearance == nil) return [self cssColorString];
	__block NSString *string = nil;
	[appearance performAsCurrentDrawingAppearance:^{ string = [[self cssColorString] retain]; }];
	return [string autorelease];
}

@end

@implementation NSImage (MailUIDarling)

+ (NSImage *)mf_imageWithSystemSymbolName:(NSString *)name
{
	return [NSImage imageWithSystemSymbolName:name accessibilityDescription:nil];
}

// QUIRK: the font gives the point size and the weight, and a scale of -1 leaves
// the scale unset (Tier 2 (black-box), macOS 26, mailui_appkit). Apple's method
// ends the process for a scale of 0 or above 3; here those leave it unset.
+ (NSImage *)mf_imageWithSystemSymbolName:(NSString *)name
	hintScale:(NSInteger)hintScale hintFont:(NSFont *)font
{
	NSImage *image = [NSImage mf_imageWithSystemSymbolName:name];
	NSImageSymbolScale scale = hintScale >= NSImageSymbolScaleSmall &&
		hintScale <= NSImageSymbolScaleLarge ? hintScale : 0;
	NSImageSymbolConfiguration *configuration;

	if (font != nil) {
		NSDictionary *traits = [[font fontDescriptor] objectForKey:NSFontTraitsAttribute];
		NSFontWeight weight = [[traits objectForKey:NSFontWeightTrait] doubleValue];
		// Apple's AppKit ends the process for a scale of 0.
		configuration = scale != 0 ?
			[NSImageSymbolConfiguration configurationWithPointSize:[font pointSize]
				weight:weight scale:scale] :
			[NSImageSymbolConfiguration configurationWithPointSize:[font pointSize]
				weight:weight];
	} else if (scale != 0) {
		configuration = [NSImageSymbolConfiguration configurationWithScale:scale];
	} else {
		return image;
	}
	return [image imageWithSymbolConfiguration:configuration];
}

@end

@implementation NSView (MailUIDarling)

// QUIRK: four edge constraints, and translatesAutoresizingMaskIntoConstraints
// stays as it is (Tier 2 (black-box), macOS 26, mailui_appkit). A nil view
// raises NSInvalidArgumentException from constraintEqualToAnchor:.
- (void)mf_pinToView:(NSView *)view
{
	[NSLayoutConstraint activateConstraints:@[
		[[self topAnchor] constraintEqualToAnchor:[view topAnchor]],
		[[self leadingAnchor] constraintEqualToAnchor:[view leadingAnchor]],
		[[self bottomAnchor] constraintEqualToAnchor:[view bottomAnchor]],
		[[self trailingAnchor] constraintEqualToAnchor:[view trailingAnchor]],
	]];
}

@end
