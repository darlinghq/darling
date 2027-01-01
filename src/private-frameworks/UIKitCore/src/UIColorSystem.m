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
/* Dynamic colors: a provider picks the concrete color for a trait collection.
 * Without an explicit collection the current one is used. */
#import <UIKit/UIColorSystem.h>
#import <UIKit/UIKitLegacyAdditions.h>
#import "UIKitPrivate.h"

@interface DarlingUIDynamicColor : UIColor {
	UIColor *(^_provider)(UITraitCollection *);
	@public
	NSString *_systemName;
}
- (instancetype)_initWithProvider:(UIColor *(^)(UITraitCollection *))provider;
@end

@implementation DarlingUIDynamicColor

- (instancetype)_initWithProvider:(UIColor *(^)(UITraitCollection *))provider
{
	/* No provider, no color: as on macOS 26.7.3. */
	if (provider == nil)
		return nil;
	if ((self = [super init]))
		_provider = [provider copy];
	return self;
}

- (UIColor *)resolvedColorWithTraitCollection:(UITraitCollection *)traits
{
	UIColor *color = _provider(traits);
	if (color == nil)
		[NSException raise:NSInternalInconsistencyException format:@"The provider of the dynamic color %p gave no color", self];
	return [color resolvedColorWithTraitCollection:traits];
}

/* The initializers and factory methods of UIColor sent to this class (that of a color an application has at hand)
 * give a color with the components they are given, which follows no traits. */
- (instancetype)init { return (id)[[UIColor alloc] init]; }

- (Class)classForCoder { return [UIColor class]; }

/* An archive that names this class itself gives a plain color. */
+ (BOOL)supportsSecureCoding { return YES; }
- (instancetype)initWithCoder:(NSCoder *)coder { return (id)[[UIColor alloc] initWithCoder:coder]; }

/* QUIRK: a system color decodes as itself, and an application's dynamic color
 * still follows the style.  Tier 2 (black-box), macOS 26.7.3:
 * https://github.com/cristim/darling/actions/runs/52043068132, test
 * uikit_color_archive.  The components are those of the light style, for a
 * reader that knows neither key.
 * GUESS: only the style is kept, not what a provider does with other traits.
 * The key for the dark color is Darling's own. */
- (void)encodeWithCoder:(NSCoder *)coder
{
	UITraitCollection *light = [UITraitCollection traitCollectionWithUserInterfaceStyle:UIUserInterfaceStyleLight];
	UITraitCollection *dark = [UITraitCollection traitCollectionWithUserInterfaceStyle:UIUserInterfaceStyleDark];
	[[self resolvedColorWithTraitCollection:light] encodeWithCoder:coder];
	if (_systemName != nil)
		[coder encodeObject:_systemName forKey:@"UISystemColorName"];
	else
		[coder encodeObject:[self resolvedColorWithTraitCollection:dark] forKey:@"DarlingDarkColor"];
}

- (UIColor *)_current
{
	return [self resolvedColorWithTraitCollection:[UITraitCollection currentTraitCollection]];
}

/* The resolved color may be a temporary, so its CGColor is kept until the
 * autorelease pool drains. */
- (CGColorRef)CGColor
{
	return (CGColorRef)CFAutorelease(CGColorRetain([[self _current] CGColor]));
}

- (BOOL)getRed:(CGFloat *)red green:(CGFloat *)green blue:(CGFloat *)blue alpha:(CGFloat *)alpha
{
	return [[self _current] getRed:red green:green blue:blue alpha:alpha];
}

- (BOOL)getWhite:(CGFloat *)white alpha:(CGFloat *)alpha
{
	return [[self _current] getWhite:white alpha:alpha];
}

- (CGFloat)redComponent { return [[self _current] redComponent]; }
- (CGFloat)greenComponent { return [[self _current] greenComponent]; }
- (CGFloat)blueComponent { return [[self _current] blueComponent]; }
- (CGFloat)alphaComponent { return [[self _current] alphaComponent]; }

- (UIColor *)colorWithAlphaComponent:(CGFloat)alpha
{
	UIColor *(^provider)(UITraitCollection *) = _provider;
	return [[DarlingUIDynamicColor alloc] _initWithProvider:^UIColor *(UITraitCollection *traits) {
		return [[provider(traits) resolvedColorWithTraitCollection:traits] colorWithAlphaComponent:alpha];
	}];
}

@end

/* The traits that choose a color, the most important first. */
enum { colorTraitCount = 5 };
typedef struct { NSInteger values[colorTraitCount]; } ColorTraits;
static const ColorTraits fallbackTraits = {
	{ UIUserInterfaceIdiomUnspecified, UIUserInterfaceStyleUnspecified, UIAccessibilityContrastNormal, UIDisplayGamutSRGB, UIUserInterfaceLevelBase }
};

static ColorTraits colorTraits(UITraitCollection *traits)
{
	BOOL dark = traits.userInterfaceStyle == UIUserInterfaceStyleDark;
	/* The level only matters in the dark style. */
	return (ColorTraits) { { traits.userInterfaceIdiom, traits.userInterfaceStyle, MAX(traits.accessibilityContrast, UIAccessibilityContrastNormal),
		MAX(traits.displayGamut, UIDisplayGamutSRGB), dark ? MAX(traits.userInterfaceLevel, UIUserInterfaceLevelBase) : UIUserInterfaceLevelBase } };
}

/* How well a color for some traits suits the wanted ones: -1 when it doesn't, and 0 for the fallback color. */
static int colorScore(ColorTraits color, ColorTraits wanted)
{
	int score = 0;
	for (int i = 0; i < colorTraitCount; i++) {
		BOOL specified = color.values[i] != fallbackTraits.values[i];
		if (specified && color.values[i] != wanted.values[i])
			return -1;
		score = score * 2 + specified;
	}
	return score;
}

@implementation UIColor (UIDynamicColors)

/* The matching order and the exception names are those of macOS 26.7.3 (Mac Catalyst). */
+ (UIColor *)_dynamicColorWithColorsByTraitCollection:(NSDictionary<UITraitCollection *, UIColor *> *)colors
{
	if ([colors count] == 0)
		[NSException raise:NSInvalidArgumentException format:@"The dictionary of colors is empty"];
	NSMutableSet *seen = [NSMutableSet set];
	for (UITraitCollection *key in colors) {
		ColorTraits traits = colorTraits(key);
		NSData *data = [NSData dataWithBytes:&traits length:sizeof(traits)];
		if ([seen containsObject:data])
			[NSException raise:NSInvalidArgumentException format:@"Two colors are given for the same traits: %@", key];
		[seen addObject:data];
	}
	if (![seen containsObject:[NSData dataWithBytes:&fallbackTraits length:sizeof(fallbackTraits)]])
		[NSException raise:NSInvalidArgumentException format:@"None of the colors is for the default traits, so there is no fallback"];

	colors = [colors copy];
	return [self colorWithDynamicProvider:^UIColor *(UITraitCollection *wanted) {
		UIColor *best = nil;
		int bestScore = -1;
		for (UITraitCollection *key in colors) {
			int score = colorScore(colorTraits(key), colorTraits(wanted));
			if (score > bestScore) {
				best = colors[key];
				bestScore = score;
			}
		}
		return best;
	}];
}

+ (UIColor *)colorWithDynamicProvider:(UIColor *(^)(UITraitCollection *))provider
{
	return [[DarlingUIDynamicColor alloc] _initWithProvider:provider];
}

- (UIColor *)initWithDynamicProvider:(UIColor *(^)(UITraitCollection *))provider
{
	return [[DarlingUIDynamicColor alloc] _initWithProvider:provider];
}

- (UIColor *)resolvedColorWithTraitCollection:(UITraitCollection *)traits
{
	return self;
}

@end

static UIColor *rgba(const uint8_t *c)
{
	return [UIColor colorWithRed:c[0] / 255.0 green:c[1] / 255.0 blue:c[2] / 255.0 alpha:c[3] / 255.0];
}

typedef const uint8_t (*StyleValues)[4];

/* The values to use for a color: those of iOS in an iOS program, where they differ, else the ones given. */
static StyleValues platformValues(const char *name, StyleValues values)
{
	static const struct { const char *name; uint8_t values[2][4]; } onIOS[] = {
#define IOS_COLOR(color, ...) { #color, { __VA_ARGS__ } },
#include "UIColorSystemValuesIOS.h"
#undef IOS_COLOR
	};
	if (_UIKitIsIOS())
		for (size_t i = 0; i < sizeof(onIOS) / sizeof(onIOS[0]); i++)
			if (strcmp(onIOS[i].name, name) == 0)
				return onIOS[i].values;
	return values;
}

/* One object per color, so that the class property is stable. */
#define SYSTEM_COLOR(name, ...) \
	+ (UIColor *)name \
	{ \
		static const uint8_t values[2][4] = { __VA_ARGS__ }; \
		static DarlingUIDynamicColor *color; \
		static dispatch_once_t once; \
		dispatch_once(&once, ^{ \
			StyleValues used = platformValues(#name, values); \
			color = [[DarlingUIDynamicColor alloc] _initWithProvider:^UIColor *(UITraitCollection *traits) { \
				return rgba(used[traits.userInterfaceStyle == UIUserInterfaceStyleDark]); \
			}]; \
			color->_systemName = @#name; \
		}); \
		return color; \
	}

@implementation UIColor (UISystemColors)

/* The light and dark values of each color, as a Mac Catalyst process reports
 * them through resolvedColorWithTraitCollection: (sRGB, 8 bits).  Those of iOS that differ are in
 * UIColorSystemValuesIOS.h. */
#include "UIColorSystemValues.h"

/* Private system color.
 * GUESS: opaque black in both light and dark styles (not yet measured on macOS). */
SYSTEM_COLOR(systemBlackColor, { 0, 0, 0, 255 }, { 0, 0, 0, 255 })

+ (UIColor *)tintColor
{
	return [self systemBlueColor];
}

/* Only the names listed here: the name comes from an archive, which must not
 * choose any other method. */
+ (UIColor *)_darlingSystemColorNamed:(NSString *)name
{
#undef SYSTEM_COLOR
#define SYSTEM_COLOR(color, ...) \
	if ([name isEqualToString:@#color]) \
		return [UIColor color];
#include "UIColorSystemValues.h"
	SYSTEM_COLOR(systemBlackColor)
	SYSTEM_COLOR(tintColor)
	SYSTEM_COLOR(blackColor)
	SYSTEM_COLOR(whiteColor)
	SYSTEM_COLOR(clearColor)
	SYSTEM_COLOR(redColor)
	SYSTEM_COLOR(greenColor)
	SYSTEM_COLOR(blueColor)
	SYSTEM_COLOR(darkGrayColor)
	SYSTEM_COLOR(lightGrayColor)
	SYSTEM_COLOR(grayColor)
	SYSTEM_COLOR(cyanColor)
	SYSTEM_COLOR(yellowColor)
	SYSTEM_COLOR(magentaColor)
	SYSTEM_COLOR(orangeColor)
	SYSTEM_COLOR(purpleColor)
	SYSTEM_COLOR(brownColor)
	SYSTEM_COLOR(groupTableViewBackgroundColor)
	SYSTEM_COLOR(viewFlipsideBackgroundColor)
	SYSTEM_COLOR(scrollViewTexturedBackgroundColor)
	SYSTEM_COLOR(underPageBackgroundColor)
	return nil;
}

/* Not public; Clock calls it. macOS reports the tint color's values. */
+ (UIColor *)_catalystAccentColor
{
	return [self tintColor];
}

@end
