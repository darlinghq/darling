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
/* UIButtonConfiguration.  The metrics (insets,
 * radii, font sizes, fill opacities) are Darling's choices: the documentation
 * gives none. */
#import "UIKitPrivate.h"
#import <UIKit/UIButtonConfiguration.h>
#import <UIKit/UITraits.h>

typedef NS_ENUM(NSInteger, DarlingButtonStyle) {
	DarlingButtonPlain,
	DarlingButtonGray,
	DarlingButtonTinted,
	DarlingButtonFilled,
	DarlingButtonGlass,
	DarlingButtonProminentGlass,
	DarlingButtonClearGlass,
};

@interface UIButtonConfiguration () {
	@public
	DarlingButtonStyle _style;
	UIColor *_styleFill; /* the background color that an update chose */
}
@end

@implementation UIButtonConfiguration

/* The Swift bridge makes an empty one only to carry its value. */
- (instancetype)init
{
	return [self _initWithStyle:DarlingButtonPlain];
}

- (instancetype)_initWithStyle:(DarlingButtonStyle)style
{
	if ((self = [super init])) {
		_style = style;
		_background = [UIBackgroundConfiguration clearConfiguration];
		[_background setCornerRadius:6];
		_automaticallyUpdateForSelection = YES;
		_titleLineBreakMode = NSLineBreakByWordWrapping;
		_subtitleLineBreakMode = NSLineBreakByWordWrapping;
		_imagePlacement = NSDirectionalRectEdgeLeading;
		_titlePadding = 1;
		[self setDefaultContentInsets];
	}
	return self;
}

static id make(Class cls, DarlingButtonStyle style)
{
	return [[cls alloc] _initWithStyle:style];
}

+ (instancetype)plainButtonConfiguration { return make(self, DarlingButtonPlain); }
+ (instancetype)borderlessButtonConfiguration { return make(self, DarlingButtonPlain); }
+ (instancetype)grayButtonConfiguration { return make(self, DarlingButtonGray); }
+ (instancetype)borderedButtonConfiguration { return make(self, DarlingButtonGray); }
+ (instancetype)tintedButtonConfiguration { return make(self, DarlingButtonTinted); }
+ (instancetype)borderedTintedButtonConfiguration { return make(self, DarlingButtonTinted); }
+ (instancetype)filledButtonConfiguration { return make(self, DarlingButtonFilled); }
+ (instancetype)borderedProminentButtonConfiguration { return make(self, DarlingButtonFilled); }
+ (instancetype)glassButtonConfiguration { return make(self, DarlingButtonGlass); }
+ (instancetype)prominentGlassButtonConfiguration { return make(self, DarlingButtonProminentGlass); }
+ (instancetype)clearGlassButtonConfiguration { return make(self, DarlingButtonClearGlass); }
+ (instancetype)prominentClearGlassButtonConfiguration { return make(self, DarlingButtonProminentGlass); }

- (NSInteger)darlingStyle { return _style; }

- (void)setDefaultContentInsets
{
	CGFloat vertical = 7, horizontal = 12;
	if (_buttonSize == UIButtonConfigurationSizeSmall || _buttonSize == UIButtonConfigurationSizeMini)
		vertical = 4, horizontal = 8;
	else if (_buttonSize == UIButtonConfigurationSizeLarge)
		vertical = 14, horizontal = 20;
	_contentInsets = (NSDirectionalEdgeInsets){ vertical, horizontal, vertical, horizontal };
}

- (void)setButtonSize:(UIButtonConfigurationSize)size
{
	_buttonSize = size;
	[self setDefaultContentInsets];
}

- (id)copyWithZone:(NSZone *)zone
{
	UIButtonConfiguration *copy = make([self class], _style);
	copy->_darlingValue = _darlingValue;
	copy->_styleFill = _styleFill;
	copy->_background = [_background copy];
	copy->_cornerStyle = _cornerStyle;
	copy->_buttonSize = _buttonSize;
	copy->_macIdiomStyle = _macIdiomStyle;
	copy->_baseForegroundColor = _baseForegroundColor;
	copy->_baseBackgroundColor = _baseBackgroundColor;
	copy->_image = _image;
	copy->_imageColorTransformer = _imageColorTransformer;
	copy->_preferredSymbolConfigurationForImage = _preferredSymbolConfigurationForImage;
	copy->_symbolContentTransition = _symbolContentTransition;
	copy->_showsActivityIndicator = _showsActivityIndicator;
	copy->_activityIndicatorColorTransformer = _activityIndicatorColorTransformer;
	copy->_title = _title;
	copy->_attributedTitle = _attributedTitle;
	copy->_titleTextAttributesTransformer = _titleTextAttributesTransformer;
	copy->_titleLineBreakMode = _titleLineBreakMode;
	copy->_subtitle = _subtitle;
	copy->_attributedSubtitle = _attributedSubtitle;
	copy->_subtitleTextAttributesTransformer = _subtitleTextAttributesTransformer;
	copy->_subtitleLineBreakMode = _subtitleLineBreakMode;
	copy->_indicator = _indicator;
	copy->_indicatorColorTransformer = _indicatorColorTransformer;
	copy->_contentInsets = _contentInsets;
	copy->_imagePlacement = _imagePlacement;
	copy->_imagePadding = _imagePadding;
	copy->_titlePadding = _titlePadding;
	copy->_titleAlignment = _titleAlignment;
	copy->_automaticallyUpdateForSelection = _automaticallyUpdateForSelection;
	return copy;
}

/* A copy with the colors filled in for the button's state; colors the
 * application set stay the base ones. */
- (instancetype)updatedConfigurationForButton:(UIButton *)button
{
	UIButtonConfiguration *copy = [self copy];
	BOOL disabled = ![button isEnabled];
	BOOL pressed = [button isHighlighted];
	BOOL selected = [button isSelected] && _automaticallyUpdateForSelection;
	UIColor *tint = [button tintColor];
	UIColor *fill = nil, *foreground = tint;
	DarlingButtonStyle style = _style;
	if (selected && (style == DarlingButtonPlain || style == DarlingButtonGray))
		style = DarlingButtonTinted;
	switch (style) {
		case DarlingButtonPlain:
			break;
		case DarlingButtonGray:
			fill = [UIColor colorWithWhite:0.5 alpha:0.16];
			break;
		case DarlingButtonTinted:
			fill = [(_baseBackgroundColor ?: tint) colorWithAlphaComponent:selected ? 0.28 : 0.16];
			break;
		case DarlingButtonFilled:
			fill = _baseBackgroundColor ?: tint;
			foreground = [UIColor whiteColor];
			break;
		case DarlingButtonGlass:
			fill = [UIColor colorWithWhite:1 alpha:0.6];
			foreground = [UIColor labelColor];
			break;
		case DarlingButtonClearGlass:
			fill = [UIColor colorWithWhite:1 alpha:0.2];
			foreground = [UIColor labelColor];
			break;
		case DarlingButtonProminentGlass:
			fill = [(_baseBackgroundColor ?: tint) colorWithAlphaComponent:0.85];
			foreground = [UIColor whiteColor];
			break;
	}
	if (_baseBackgroundColor != nil && (style == DarlingButtonPlain || style == DarlingButtonGray))
		fill = _baseBackgroundColor;
	foreground = _baseForegroundColor ?: foreground;
	if (disabled) {
		foreground = [UIColor colorWithWhite:0.5 alpha:0.6];
		if (fill != nil)
			fill = [UIColor colorWithWhite:0.5 alpha:0.16];
	} else if (pressed) {
		foreground = [foreground colorWithAlphaComponent:0.7];
		if (fill != nil)
			fill = [fill colorWithAlphaComponent:0.7];
	}
	copy->_baseForegroundColor = foreground;
	/* A background color that the application set stays. */
	UIColor *own = [_background backgroundColor];
	if (fill != nil && (own == nil || own == _styleFill || [own isEqual:[UIColor clearColor]])) {
		copy->_styleFill = fill;
		[copy->_background setBackgroundColor:fill];
	}
	return copy;
}

+ (BOOL)supportsSecureCoding { return YES; }

/* What Interface Builder archives. */
- (void)_decodeNibConfiguration:(NSCoder *)coder
{
	UIBackgroundConfiguration *background = [coder decodeObjectForKey:@"UIButtonConfigurationBackground"];
	if (background != nil)
		_background = background;
	_cornerStyle = [coder decodeIntegerForKey:@"UIButtonConfigurationCornerStyle"];
	[self setButtonSize:[coder decodeIntegerForKey:@"UIButtonConfigurationButtonSize"]];
	_macIdiomStyle = [coder decodeIntegerForKey:@"UIButtonConfigurationMacIdiomStyle"];
	_baseBackgroundColor = [coder decodeObjectForKey:@"UIButtonConfigurationBaseBackgroundColor"];
	_baseForegroundColor = [coder decodeObjectForKey:@"UIButtonConfigurationBaseForegroundColor"];
	_image = [coder decodeObjectForKey:@"UIButtonConfigurationImage"];
	_showsActivityIndicator = [coder decodeBoolForKey:@"UIButtonConfigurationShowsActivityIndicator"];
	for (int subtitle = 0; subtitle < 2; subtitle++) {
		id text = [coder decodeObjectForKey:subtitle ? @"UIButtonConfigurationSubtitle" : @"UIButtonConfigurationTitle"];
		if (![text isKindOfClass:[NSAttributedString class]]) {
			if (subtitle)
				_subtitle = text;
			else
				_title = text;
		} else if ([text length] > 0) {
			if ([[text attributesAtIndex:0 effectiveRange:NULL] count] == 0) {
				if (subtitle)
					_subtitle = [text string];
				else
					_title = [text string];
			} else if (subtitle) {
				_attributedSubtitle = text;
				_subtitle = [text string];
			} else {
				_attributedTitle = text;
				_title = [text string];
			}
		}
	}
	if ([coder containsValueForKey:@"UIButtonConfigurationImagePlacement"])
		_imagePlacement = [coder decodeIntegerForKey:@"UIButtonConfigurationImagePlacement"];
	_imagePadding = [coder decodeDoubleForKey:@"UIButtonConfigurationImagePadding"];
	if ([coder containsValueForKey:@"UIButtonConfigurationTitlePadding"])
		_titlePadding = [coder decodeDoubleForKey:@"UIButtonConfigurationTitlePadding"];
	_titleAlignment = [coder decodeIntegerForKey:@"UIButtonConfigurationTitleAlignment"];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ([coder containsValueForKey:@"UIButtonConfigurationButtonStyle"]) {
		if ((self = [self _initWithStyle:[coder decodeIntegerForKey:@"UIButtonConfigurationButtonStyle"]]))
			[self _decodeNibConfiguration:coder];
		return self;
	}
	if ((self = [self _initWithStyle:[coder decodeIntegerForKey:@"style"]])) {
		_title = [coder decodeObjectOfClass:[NSString class] forKey:@"title"];
		_subtitle = [coder decodeObjectOfClass:[NSString class] forKey:@"subtitle"];
		_cornerStyle = [coder decodeIntegerForKey:@"cornerStyle"];
		[self setButtonSize:[coder decodeIntegerForKey:@"buttonSize"]];
		_imagePadding = [coder decodeDoubleForKey:@"imagePadding"];
	}
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeInteger:_style forKey:@"style"];
	[coder encodeObject:_title forKey:@"title"];
	[coder encodeObject:_subtitle forKey:@"subtitle"];
	[coder encodeInteger:_cornerStyle forKey:@"cornerStyle"];
	[coder encodeInteger:_buttonSize forKey:@"buttonSize"];
	[coder encodeDouble:_imagePadding forKey:@"imagePadding"];
}

@end
