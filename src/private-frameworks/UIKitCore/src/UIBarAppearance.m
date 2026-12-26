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
/* The bar appearance objects: plain data that the bars read when they build
 * their views. */
#import "UIKitPrivate.h"
#import "UIKitBarsPrivate.h"

@implementation UIBarButtonItemStateAppearance {
@public
	NSDictionary *_titleTextAttributes;
	UIOffset _titlePositionAdjustment;
	UIImage *_backgroundImage;
	UIOffset _backgroundImagePositionAdjustment;
}

- (id)copyState
{
	UIBarButtonItemStateAppearance *copy = [[UIBarButtonItemStateAppearance alloc] init];
	copy->_titleTextAttributes = _titleTextAttributes;
	copy->_titlePositionAdjustment = _titlePositionAdjustment;
	copy->_backgroundImage = _backgroundImage;
	copy->_backgroundImagePositionAdjustment = _backgroundImagePositionAdjustment;
	return copy;
}

- (NSDictionary *)titleTextAttributes { return _titleTextAttributes ?: @{}; }
- (void)setTitleTextAttributes:(NSDictionary *)attributes { _titleTextAttributes = [attributes copy]; }
- (UIOffset)titlePositionAdjustment { return _titlePositionAdjustment; }
- (void)setTitlePositionAdjustment:(UIOffset)offset { _titlePositionAdjustment = offset; }
- (UIImage *)backgroundImage { return _backgroundImage; }
- (void)setBackgroundImage:(UIImage *)image { _backgroundImage = image; }
- (UIOffset)backgroundImagePositionAdjustment { return _backgroundImagePositionAdjustment; }
- (void)setBackgroundImagePositionAdjustment:(UIOffset)offset { _backgroundImagePositionAdjustment = offset; }

@end

@implementation UIBarButtonItemAppearance {
	UIBarButtonItemStateAppearance *_normal;
	UIBarButtonItemStateAppearance *_highlighted;
	UIBarButtonItemStateAppearance *_disabled;
	UIBarButtonItemStateAppearance *_focused;
	UIBarButtonItemStyle _style;
}

- (instancetype)init { return [(UIBarButtonItemAppearance *)self initWithStyle:UIBarButtonItemStylePlain]; }

- (instancetype)initWithStyle:(UIBarButtonItemStyle)style
{
	if ((self = [super init]))
		[self configureWithDefaultForStyle:style];
	return self;
}

- (void)configureWithDefaultForStyle:(UIBarButtonItemStyle)style
{
	_style = style;
	_normal = [[UIBarButtonItemStateAppearance alloc] init];
	_highlighted = [[UIBarButtonItemStateAppearance alloc] init];
	_disabled = [[UIBarButtonItemStateAppearance alloc] init];
	_focused = [[UIBarButtonItemStateAppearance alloc] init];
}

- (UIBarButtonItemStateAppearance *)normal { return _normal; }
- (UIBarButtonItemStateAppearance *)highlighted { return _highlighted; }
- (UIBarButtonItemStateAppearance *)disabled { return _disabled; }
- (UIBarButtonItemStateAppearance *)focused { return _focused; }

- (id)copyWithZone:(NSZone *)zone
{
	UIBarButtonItemAppearance *copy = [(UIBarButtonItemAppearance *)[[self class] allocWithZone:zone] initWithStyle:_style];
	copy->_normal = [_normal copyState];
	copy->_highlighted = [_highlighted copyState];
	copy->_disabled = [_disabled copyState];
	copy->_focused = [_focused copyState];
	return copy;
}

/* Only the style survives archiving; the state attributes are not archived. */
- (instancetype)initWithCoder:(NSCoder *)coder
{
	return [self initWithStyle:(UIBarButtonItemStyle)[coder decodeIntegerForKey:@"style"]];
}

- (void)encodeWithCoder:(NSCoder *)coder { [coder encodeInteger:_style forKey:@"style"]; }

@end

@implementation UITabBarItemStateAppearance {
@public
	NSDictionary *_titleTextAttributes;
	UIOffset _titlePositionAdjustment;
	UIColor *_iconColor;
	UIOffset _badgePositionAdjustment;
	UIColor *_badgeBackgroundColor;
	NSDictionary *_badgeTextAttributes;
	UIOffset _badgeTitlePositionAdjustment;
}

- (id)copyState
{
	UITabBarItemStateAppearance *copy = [[UITabBarItemStateAppearance alloc] init];
	copy->_titleTextAttributes = _titleTextAttributes;
	copy->_titlePositionAdjustment = _titlePositionAdjustment;
	copy->_iconColor = _iconColor;
	copy->_badgePositionAdjustment = _badgePositionAdjustment;
	copy->_badgeBackgroundColor = _badgeBackgroundColor;
	copy->_badgeTextAttributes = _badgeTextAttributes;
	copy->_badgeTitlePositionAdjustment = _badgeTitlePositionAdjustment;
	return copy;
}

- (NSDictionary *)titleTextAttributes { return _titleTextAttributes ?: @{}; }
- (void)setTitleTextAttributes:(NSDictionary *)attributes { _titleTextAttributes = [attributes copy]; }
- (UIOffset)titlePositionAdjustment { return _titlePositionAdjustment; }
- (void)setTitlePositionAdjustment:(UIOffset)offset { _titlePositionAdjustment = offset; }
- (UIColor *)iconColor { return _iconColor; }
- (void)setIconColor:(UIColor *)color { _iconColor = [color copy]; }
- (UIOffset)badgePositionAdjustment { return _badgePositionAdjustment; }
- (void)setBadgePositionAdjustment:(UIOffset)offset { _badgePositionAdjustment = offset; }
- (UIColor *)badgeBackgroundColor { return _badgeBackgroundColor; }
- (void)setBadgeBackgroundColor:(UIColor *)color { _badgeBackgroundColor = [color copy]; }
- (NSDictionary *)badgeTextAttributes { return _badgeTextAttributes ?: @{}; }
- (void)setBadgeTextAttributes:(NSDictionary *)attributes { _badgeTextAttributes = [attributes copy]; }
- (UIOffset)badgeTitlePositionAdjustment { return _badgeTitlePositionAdjustment; }
- (void)setBadgeTitlePositionAdjustment:(UIOffset)offset { _badgeTitlePositionAdjustment = offset; }

@end

@implementation UITabBarItemAppearance {
	UITabBarItemStateAppearance *_normal;
	UITabBarItemStateAppearance *_selected;
	UITabBarItemStateAppearance *_disabled;
	UITabBarItemStateAppearance *_focused;
	UITabBarItemAppearanceStyle _style;
}

- (instancetype)init { return [(UITabBarItemAppearance *)self initWithStyle:UITabBarItemAppearanceStyleStacked]; }

- (instancetype)initWithStyle:(UITabBarItemAppearanceStyle)style
{
	if ((self = [super init]))
		[self configureWithDefaultForStyle:style];
	return self;
}

- (void)configureWithDefaultForStyle:(UITabBarItemAppearanceStyle)style
{
	_style = style;
	_normal = [[UITabBarItemStateAppearance alloc] init];
	_selected = [[UITabBarItemStateAppearance alloc] init];
	_disabled = [[UITabBarItemStateAppearance alloc] init];
	_focused = [[UITabBarItemStateAppearance alloc] init];
}

- (UITabBarItemStateAppearance *)normal { return _normal; }
- (UITabBarItemStateAppearance *)selected { return _selected; }
- (UITabBarItemStateAppearance *)disabled { return _disabled; }
- (UITabBarItemStateAppearance *)focused { return _focused; }

- (id)copyWithZone:(NSZone *)zone
{
	UITabBarItemAppearance *copy = [(UITabBarItemAppearance *)[[self class] allocWithZone:zone] initWithStyle:_style];
	copy->_normal = [_normal copyState];
	copy->_selected = [_selected copyState];
	copy->_disabled = [_disabled copyState];
	copy->_focused = [_focused copyState];
	return copy;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	return [self initWithStyle:(UITabBarItemAppearanceStyle)[coder decodeIntegerForKey:@"style"]];
}

- (void)encodeWithCoder:(NSCoder *)coder { [coder encodeInteger:_style forKey:@"style"]; }

@end

@implementation UIBarAppearance {
	NSInteger _idiom;
	UIColor *_backgroundColor;
	UIImage *_backgroundImage;
	NSInteger _contentMode;
	UIBlurEffect *_backgroundEffect;
	UIColor *_shadowColor;
	UIImage *_shadowImage;
}

- (instancetype)init
{
	return [self initWithIdiom:[[UIDevice currentDevice] userInterfaceIdiom]];
}

- (instancetype)initWithIdiom:(NSInteger)idiom
{
	if ((self = [super init])) {
		_idiom = idiom;
		_contentMode = UIViewContentModeScaleToFill;
	}
	return self;
}

/* Takes the properties the receiver's class shares with the other's. */
- (instancetype)initWithBarAppearance:(UIBarAppearance *)appearance
{
	if ((self = [self initWithIdiom:[appearance idiom]]))
		[self _takeFrom:appearance];
	return self;
}

- (void)_takeFrom:(UIBarAppearance *)other
{
	_idiom = other->_idiom;
	_backgroundColor = other->_backgroundColor;
	_backgroundImage = other->_backgroundImage;
	_contentMode = other->_contentMode;
	_backgroundEffect = other->_backgroundEffect;
	_shadowColor = other->_shadowColor;
	_shadowImage = other->_shadowImage;
}

- (id)copyWithZone:(NSZone *)zone
{
	UIBarAppearance *copy = [[[self class] allocWithZone:zone] init];
	[copy _takeFrom:self];
	return copy;
}

- (instancetype)initWithCoder:(NSCoder *)coder { return [self init]; }
- (void)encodeWithCoder:(NSCoder *)coder {}

- (void)configureWithDefaultBackground { _backgroundColor = nil; _backgroundImage = nil; }
- (void)configureWithOpaqueBackground { _backgroundColor = [UIColor whiteColor]; _backgroundImage = nil; _backgroundEffect = nil; }
- (void)configureWithTransparentBackground { _backgroundColor = [UIColor clearColor]; _backgroundImage = nil; _backgroundEffect = nil; }
- (NSInteger)idiom { return _idiom; }
- (UIColor *)backgroundColor { return _backgroundColor; }
- (void)setBackgroundColor:(UIColor *)color { _backgroundColor = [color copy]; }
- (UIImage *)backgroundImage { return _backgroundImage; }
- (void)setBackgroundImage:(UIImage *)image { _backgroundImage = image; }
- (NSInteger)backgroundImageContentMode { return _contentMode; }
- (void)setBackgroundImageContentMode:(NSInteger)mode { _contentMode = mode; }
- (UIBlurEffect *)backgroundEffect { return _backgroundEffect; }
- (void)setBackgroundEffect:(UIBlurEffect *)effect { _backgroundEffect = [effect copy]; }
- (UIColor *)shadowColor { return _shadowColor; }
- (void)setShadowColor:(UIColor *)color { _shadowColor = [color copy]; }
- (UIImage *)shadowImage { return _shadowImage; }
- (void)setShadowImage:(UIImage *)image { _shadowImage = image; }

@end

#define BUTTON_APPEARANCE(ivar, getter, setter, style) \
	- (UIBarButtonItemAppearance *)getter \
	{ \
		if (ivar == nil) \
			ivar = [[UIBarButtonItemAppearance alloc] initWithStyle:style]; \
		return ivar; \
	} \
	- (void)setter:(UIBarButtonItemAppearance *)appearance { ivar = [appearance copy]; }

@implementation UINavigationBarAppearance {
	NSDictionary *_titleAttributes;
	NSDictionary *_largeAttributes;
	NSDictionary *_subtitleAttributes;
	NSDictionary *_largeSubtitleAttributes;
	UIOffset _titleOffset;
	UIBarButtonItemAppearance *_button;
	UIBarButtonItemAppearance *_prominent;
	UIBarButtonItemAppearance *_done;
	UIBarButtonItemAppearance *_back;
	UIImage *_indicator;
	UIImage *_indicatorMask;
}

- (void)_takeFrom:(UIBarAppearance *)appearance
{
	[super _takeFrom:appearance];
	if (![appearance isKindOfClass:[UINavigationBarAppearance class]])
		return;
	UINavigationBarAppearance *other = (UINavigationBarAppearance *)appearance;
	_titleAttributes = other->_titleAttributes;
	_largeAttributes = other->_largeAttributes;
	_subtitleAttributes = other->_subtitleAttributes;
	_largeSubtitleAttributes = other->_largeSubtitleAttributes;
	_titleOffset = other->_titleOffset;
	_button = [other->_button copy];
	_prominent = [other->_prominent copy];
	_done = [other->_done copy];
	_back = [other->_back copy];
	_indicator = other->_indicator;
	_indicatorMask = other->_indicatorMask;
}

- (NSDictionary *)titleTextAttributes { return _titleAttributes ?: @{}; }
- (void)setTitleTextAttributes:(NSDictionary *)attributes { _titleAttributes = [attributes copy]; }
- (NSDictionary *)largeTitleTextAttributes { return _largeAttributes ?: @{}; }
- (void)setLargeTitleTextAttributes:(NSDictionary *)attributes { _largeAttributes = [attributes copy]; }
- (NSDictionary *)subtitleTextAttributes { return _subtitleAttributes ?: @{}; }
- (void)setSubtitleTextAttributes:(NSDictionary *)attributes { _subtitleAttributes = [attributes copy]; }
- (NSDictionary *)largeSubtitleTextAttributes { return _largeSubtitleAttributes ?: @{}; }
- (void)setLargeSubtitleTextAttributes:(NSDictionary *)attributes { _largeSubtitleAttributes = [attributes copy]; }
- (UIOffset)titlePositionAdjustment { return _titleOffset; }
- (void)setTitlePositionAdjustment:(UIOffset)offset { _titleOffset = offset; }
BUTTON_APPEARANCE(_button, buttonAppearance, setButtonAppearance, UIBarButtonItemStylePlain)
BUTTON_APPEARANCE(_prominent, prominentButtonAppearance, setProminentButtonAppearance, UIBarButtonItemStyleDone)
BUTTON_APPEARANCE(_done, doneButtonAppearance, setDoneButtonAppearance, UIBarButtonItemStyleDone)
BUTTON_APPEARANCE(_back, backButtonAppearance, setBackButtonAppearance, UIBarButtonItemStylePlain)
- (UIImage *)backIndicatorImage { return _indicator ?: [UIImage systemImageNamed:@"chevron.backward"]; }
- (UIImage *)backIndicatorTransitionMaskImage { return _indicatorMask ?: [self backIndicatorImage]; }

/* Both images, or neither, replace the default indicator. */
- (void)setBackIndicatorImage:(UIImage *)image transitionMaskImage:(UIImage *)mask
{
	_indicator = image != nil && mask != nil ? image : nil;
	_indicatorMask = image != nil && mask != nil ? mask : nil;
}

@end

@implementation UIToolbarAppearance {
	UIBarButtonItemAppearance *_button;
	UIBarButtonItemAppearance *_prominent;
	UIBarButtonItemAppearance *_done;
}

- (void)_takeFrom:(UIBarAppearance *)appearance
{
	[super _takeFrom:appearance];
	if (![appearance isKindOfClass:[UIToolbarAppearance class]])
		return;
	UIToolbarAppearance *other = (UIToolbarAppearance *)appearance;
	_button = [other->_button copy];
	_prominent = [other->_prominent copy];
	_done = [other->_done copy];
}

BUTTON_APPEARANCE(_button, buttonAppearance, setButtonAppearance, UIBarButtonItemStylePlain)
BUTTON_APPEARANCE(_prominent, prominentButtonAppearance, setProminentButtonAppearance, UIBarButtonItemStyleDone)
BUTTON_APPEARANCE(_done, doneButtonAppearance, setDoneButtonAppearance, UIBarButtonItemStyleDone)

@end

#define ITEM_APPEARANCE(ivar, getter, setter, style) \
	- (UITabBarItemAppearance *)getter \
	{ \
		if (ivar == nil) \
			ivar = [[UITabBarItemAppearance alloc] initWithStyle:style]; \
		return ivar; \
	} \
	- (void)setter:(UITabBarItemAppearance *)appearance { ivar = [appearance copy]; }

@implementation UITabBarAppearance {
	UITabBarItemAppearance *_stacked;
	UITabBarItemAppearance *_inline;
	UITabBarItemAppearance *_compact;
	UIColor *_indicatorTint;
	UIImage *_indicatorImage;
	UITabBarItemPositioning _positioning;
	CGFloat _itemWidth;
	CGFloat _itemSpacing;
}

- (void)_takeFrom:(UIBarAppearance *)appearance
{
	[super _takeFrom:appearance];
	if (![appearance isKindOfClass:[UITabBarAppearance class]])
		return;
	UITabBarAppearance *other = (UITabBarAppearance *)appearance;
	_stacked = [other->_stacked copy];
	_inline = [other->_inline copy];
	_compact = [other->_compact copy];
	_indicatorTint = other->_indicatorTint;
	_indicatorImage = other->_indicatorImage;
	_positioning = other->_positioning;
	_itemWidth = other->_itemWidth;
	_itemSpacing = other->_itemSpacing;
}

ITEM_APPEARANCE(_stacked, stackedLayoutAppearance, setStackedLayoutAppearance, UITabBarItemAppearanceStyleStacked)
ITEM_APPEARANCE(_inline, inlineLayoutAppearance, setInlineLayoutAppearance, UITabBarItemAppearanceStyleInline)
ITEM_APPEARANCE(_compact, compactInlineLayoutAppearance, setCompactInlineLayoutAppearance, UITabBarItemAppearanceStyleCompactInline)
- (UIColor *)selectionIndicatorTintColor { return _indicatorTint; }
- (void)setSelectionIndicatorTintColor:(UIColor *)color { _indicatorTint = [color copy]; }
- (UIImage *)selectionIndicatorImage { return _indicatorImage; }
- (void)setSelectionIndicatorImage:(UIImage *)image { _indicatorImage = image; }
- (UITabBarItemPositioning)stackedItemPositioning { return _positioning; }
- (void)setStackedItemPositioning:(UITabBarItemPositioning)positioning { _positioning = positioning; }
- (CGFloat)stackedItemWidth { return _itemWidth; }
- (void)setStackedItemWidth:(CGFloat)width { _itemWidth = width; }
- (CGFloat)stackedItemSpacing { return _itemSpacing; }
- (void)setStackedItemSpacing:(CGFloat)spacing { _itemSpacing = spacing; }

@end
