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
/* A blur effect without a blur: a translucent backdrop in the effect's tone,
 * below the content view. */
#import "UIKitPrivate.h"
#import "UIKitNibCoding.h"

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

/* A glass effect draws like a light material; grouping has no visual. */
@implementation UIGlassEffect {
	UIGlassEffectStyle _style;
}
+ (UIGlassEffect *)effectWithStyle:(UIGlassEffectStyle)style
{
	UIGlassEffect *effect = [[UIGlassEffect alloc] init];
	effect->_style = style;
	return effect;
}
@end

@implementation UIGlassContainerEffect
@end

@implementation UIVisualEffectView {
	UIView *_contentView;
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

- (void)_updateBackdrop
{
	if ([_effect isKindOfClass:[UIGlassEffect class]]) {
		UIColor *tint = [(UIGlassEffect *)_effect tintColor];
		/* The tint keeps its own alpha: applications put light titles on an opaque tint, which must not wash out.
		 * GUESS: how opaque macOS draws tinted glass was not measured. Test: tests/src/uikit_glass_effect_tint.m */
		[self setBackgroundColor:tint != nil ? tint : [UIColor colorWithWhite:0.96 alpha:0.6]];
		return;
	}
	if (![_effect isKindOfClass:[UIBlurEffect class]]) {
		[self setBackgroundColor:nil];
		return;
	}
	UIBlurEffectStyle style = [(UIBlurEffect *)_effect _style];
	BOOL dark = style == UIBlurEffectStyleDark || style >= UIBlurEffectStyleSystemUltraThinMaterialDark;
	/* The styles that follow the system appearance. */
	if (style >= UIBlurEffectStyleRegular && style <= UIBlurEffectStyleSystemChromeMaterial)
		dark = [[self traitCollection] userInterfaceStyle] == UIUserInterfaceStyleDark;
	CGFloat alpha = style == UIBlurEffectStyleExtraLight ? 0.92 : 0.82;
	[self setBackgroundColor:[UIColor colorWithWhite:dark ? 0.12 : 0.96 alpha:alpha]];
}

- (void)traitCollectionDidChange:(UITraitCollection *)previous
{
	[super traitCollectionDidChange:previous];
	[self _updateBackdrop];
}

@end
