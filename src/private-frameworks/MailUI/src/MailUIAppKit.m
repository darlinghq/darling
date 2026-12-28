/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/*
 * What MailUI adds to AppKit's classes. The behaviour was observed on macOS 26
 * through respondsToSelector:, the type encoding of each method and calls to it
 * (Tier 2, black-box); tests/src/mailui_appkit.m checks it.
 */

#import <AppKit/AppKit.h>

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
