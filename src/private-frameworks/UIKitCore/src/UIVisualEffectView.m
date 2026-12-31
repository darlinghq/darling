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
#import "UIKitPrivate.h"
#import "UIKitNibCoding.h"

@interface CALayer (UIKitBackdropFallback)
@property (nonatomic) CGColorRef darlingFallbackColor;
@end

@interface NSObject (UIKitBackdropFilter)
+ (id)filterWithType:(NSString *)type;
@end

typedef struct {
	CGFloat radius, light, lightAlpha, dark, darkAlpha;
} UIKitMaterial;

/* GUESS: blur radii and tint strengths for the public style families and glass. */
static const UIKitMaterial materials[] = {
	[UIBlurEffectStyleExtraLight]              = {14, .98, .78, .98, .78},
	[UIBlurEffectStyleLight]                   = {14, .96, .65, .96, .65},
	[UIBlurEffectStyleDark]                    = {14, .12, .62, .12, .62},
	[UIBlurEffectStyleRegular]                 = {14, .96, .55, .19, .45},
	[UIBlurEffectStyleProminent]               = {14, .97, .73, .18, .64},
	[UIBlurEffectStyleSystemUltraThinMaterial] = {14, .97, .23, .23, .22},
	[UIBlurEffectStyleSystemThinMaterial]      = {14, .97, .35, .22, .32},
	[UIBlurEffectStyleSystemMaterial]          = {14, .97, .50, .21, .46},
	[UIBlurEffectStyleSystemThickMaterial]     = {14, .97, .67, .20, .62},
	[UIBlurEffectStyleSystemChromeMaterial]    = {14, .97, .80, .18, .76},
};
static const UIKitMaterial glassMaterials[] = {
	/* QUIRK: the dark balloon blends blurred window content with gray.
	 * Evidence: maintainer's black-box picture of macOS 26 or later (tier 2).
	 * Test: uikit_blur_backgrounds. GUESS: the light gray and its opacity. */
	[UIKitBackdropPopover - UIKitBackdropPopover]    = {14, .97, .65, .45, .35},
	[UIKitBackdropGlass - UIKitBackdropPopover]      = {14, .96, .60, .24, .45},
	[UIKitBackdropClearGlass - UIKitBackdropPopover] = {8, .96, .24, .24, .20},
	[UIKitBackdropBarGlass - UIKitBackdropPopover]   = {14, .96, .22, .22, .25},
};

UIColor *_UIKitConfigureBackdrop(CALayer *__strong *target, NSInteger material, UITraitCollection *traits,
                                UIColor *tint)
{
	BOOL dark = [traits userInterfaceStyle] == UIUserInterfaceStyleDark;
	UIColor *legacy;
	UIKitMaterial values;
	if (material >= UIKitBackdropPopover && material < 0) {
		values = glassMaterials[material - UIKitBackdropPopover];
		if (material == UIKitBackdropPopover)
			legacy = [UIColor colorWithWhite:dark ? .2 : .96 alpha:1];
		else if (material == UIKitBackdropBarGlass)
			legacy = tint ?: [UIColor colorWithWhite:.5 alpha:.16];
		else
			legacy = tint ?: [UIColor colorWithWhite:.96 alpha:.60];
	} else {
		NSInteger family = material;
		BOOL legacyDark = material == UIBlurEffectStyleDark || material >= UIBlurEffectStyleSystemUltraThinMaterialDark;
		if (material >= UIBlurEffectStyleSystemUltraThinMaterialLight &&
		    material <= UIBlurEffectStyleSystemChromeMaterialDark) {
			family = UIBlurEffectStyleSystemUltraThinMaterial +
			         (material - UIBlurEffectStyleSystemUltraThinMaterialLight) % 5;
			dark = legacyDark;
		}
		if (material >= UIBlurEffectStyleRegular && material <= UIBlurEffectStyleSystemChromeMaterial)
			legacyDark = dark;
		legacy = [UIColor colorWithWhite:legacyDark ? .12 : .96
		                           alpha:material == UIBlurEffectStyleExtraLight ? .92 : .82];
		if (family < 0 || family > UIBlurEffectStyleSystemChromeMaterial || materials[family].radius == 0)
			family = UIBlurEffectStyleRegular;
		values = materials[family];
	}
	if (target == NULL)
		return legacy;
	/* The tint keeps its own alpha, including an opaque tint. */
	UIColor *color = tint ?: [UIColor colorWithWhite:dark ? values.dark : values.light
	                                          alpha:dark ? values.darkAlpha : values.lightAlpha];
	CALayer *layer = *target;
	if (layer == nil)
		*target = layer = [NSClassFromString(@"CABackdropLayer") layer];
	if (layer != nil) {
		id blur = [[layer backgroundFilters] firstObject];
		if ([[blur valueForKey:@"inputRadius"] doubleValue] != values.radius) {
			blur = [NSClassFromString(@"CAFilter") filterWithType:@"gaussianBlur"];
			if (blur == nil) {
				[layer removeFromSuperlayer];
				*target = nil;
				return legacy;
			}
			[blur setValue:@(values.radius) forKey:@"inputRadius"];
			[layer setBackgroundFilters:@[blur]];
		}
		[layer setBackgroundColor:[[color resolvedColorWithTraitCollection:traits] CGColor]];
		[layer setDarlingFallbackColor:[[legacy resolvedColorWithTraitCollection:traits] CGColor]];
	}
	return legacy;
}

@implementation UIVisualEffect {
	id _captureGroup;
}
/* Private capture-group copy effect; stores the capture group for round-trip
 * compatibility, backdrop copy rendering is not yet modeled. */
+ (instancetype)_effectCopyingFromCaptureGroup:(id)captureGroup
{
	UIVisualEffect *effect = [[self alloc] init];
	if (effect != nil)
		effect->_captureGroup = captureGroup;
	return effect;
}
- (id)_captureGroup { return _captureGroup; }
- (id)copyWithZone:(NSZone *)zone { return self; }
@end

@implementation UIBlurEffect {
	@public
	UIBlurEffectStyle _style;
}
+ (UIBlurEffect *)effectWithStyle:(UIBlurEffectStyle)style
{
	UIBlurEffect *effect = [[UIBlurEffect alloc] init];
	effect->_style = style;
	return effect;
}
- (UIBlurEffectStyle)_style { return _style; }
@end

@implementation UIVibrancyEffect
+ (UIVibrancyEffect *)effectForBlurEffect:(UIBlurEffect *)blurEffect
{
	return [[UIVibrancyEffect alloc] init];
}
@end

/* Glass grouping stores its layout spacing separately from the material. */
@implementation UIGlassEffect {
	UIGlassEffectStyle _style;
}
+ (UIGlassEffect *)effectWithStyle:(UIGlassEffectStyle)style
{
	UIGlassEffect *effect = [[UIGlassEffect alloc] init];
	effect->_style = style;
	return effect;
}
- (UIGlassEffectStyle)_style { return _style; }
@end

@implementation UIGlassContainerEffect
@end

@implementation UIVisualEffectView {
	UIView *_contentView;
	CALayer *_backdrop;
	UIVisualEffect *_effect;
	NSString *_groupName;
	__weak id _captureView;
}

- (instancetype)initWithFrame:(CGRect)frame
{
	if ((self = [self initWithEffect:nil]))
		[self setFrame:frame];
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder]))
		[self _effectViewInit];
	if (self != nil)
		UINibDecodeVisualEffectView(self, coder);
	return self;
}

- (void)_effectViewInit
{
	_contentView = [[UIView alloc] initWithFrame:[self bounds]];
	[_contentView setAutoresizingMask:UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight];
	[self addSubview:_contentView];
}

- (instancetype)initWithEffect:(UIVisualEffect *)effect
{
	if ((self = [super initWithFrame:CGRectZero])) {
		[self _effectViewInit];
		[self setEffect:effect];
	}
	return self;
}

- (UIView *)contentView { return _contentView; }
- (UIVisualEffect *)effect { return _effect; }

/* Private backdrop group name and capture view.  GUESS: copied NSString and
 * weak id defaulting to nil (not yet measured on macOS; weak avoids retain
 * cycles in view hierarchies); Darling stores both without grouping backdrop
 * capture across views. */
- (nullable NSString *)_groupName { return _groupName; }
- (void)_setGroupName:(nullable NSString *)groupName { _groupName = [groupName copy]; }
- (nullable id)_captureView { return _captureView; }
- (void)_setCaptureView:(nullable id)captureView { _captureView = captureView; }

- (void)setEffect:(UIVisualEffect *)effect
{
	_effect = [effect copy];
	[self _updateBackdrop];
}

- (void)setBounds:(CGRect)bounds
{
	[super setBounds:bounds];
	[_backdrop setFrame:[self bounds]];
}

- (void)_updateBackdrop
{
	NSInteger material;
	UIColor *tint = nil;
	if ([_effect isKindOfClass:[UIGlassEffect class]]) {
		UIGlassEffect *glass = (UIGlassEffect *)_effect;
		material = [glass _style] == UIGlassEffectStyleClear ? UIKitBackdropClearGlass : UIKitBackdropGlass;
		tint = [glass tintColor];
	} else if ([_effect isKindOfClass:[UIBlurEffect class]]) {
		material = [(UIBlurEffect *)_effect _style];
	} else {
		[_backdrop removeFromSuperlayer];
		_backdrop = nil;
		[self setBackgroundColor:nil];
		return;
	}

	UIColor *fallback = _UIKitConfigureBackdrop(&_backdrop, material, [self traitCollection], tint);
	[self setBackgroundColor:fallback];
	if (_backdrop != nil && [_backdrop superlayer] == nil) {
		[_backdrop setDarlingFillsSuperlayerBounds:YES];
		[_backdrop setFrame:[self bounds]];
		[[self layer] insertSublayer:_backdrop atIndex:0];
	}
}

- (void)traitCollectionDidChange:(UITraitCollection *)previous
{
	[super traitCollectionDidChange:previous];
	[self _updateBackdrop];
}

@end
