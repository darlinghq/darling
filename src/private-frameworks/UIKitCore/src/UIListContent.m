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
#import "UIKitScrolling.h"
#import <UIKit/UIShapes.h>
#import <QuartzCore/QuartzCore.h>
#import <objc/runtime.h>

/* Margins and paddings are Darling's choices; UIKit documents none. */
static const CGFloat listMargin = 16;
static const CGFloat listVerticalMargin = 11;
static const CGFloat listImagePadding = 12;

@implementation UIListContentTextProperties
@synthesize font = _font, color = _color, numberOfLines = _numberOfLines, alignment = _alignment;

- (id)copyWithZone:(NSZone *)zone
{
	UIListContentTextProperties *copy = [[[self class] allocWithZone:zone] init];
	copy.font = _font;
	copy.color = _color;
	copy.numberOfLines = _numberOfLines;
	copy.alignment = _alignment;
	return copy;
}

@end

@implementation UIListContentImageProperties
@synthesize maximumSize = _maximumSize, cornerRadius = _cornerRadius, tintColor = _tintColor;

- (id)copyWithZone:(NSZone *)zone
{
	UIListContentImageProperties *copy = [[[self class] allocWithZone:zone] init];
	copy.maximumSize = _maximumSize;
	copy.cornerRadius = _cornerRadius;
	copy.tintColor = _tintColor;
	return copy;
}

@end

@implementation UIListContentConfiguration {
	UIListContentTextProperties *_textProperties, *_secondaryTextProperties;
	UIListContentImageProperties *_imageProperties;
}

@synthesize text = _text, attributedText = _attributedText, secondaryText = _secondaryText, image = _image;
@synthesize layoutMargins = _layoutMargins, imageToTextPadding = _imageToTextPadding;
@synthesize textToSecondaryTextVerticalPadding = _textToSecondaryTextVerticalPadding;
@synthesize prefersSideBySideTextAndSecondaryText = _prefersSideBySideTextAndSecondaryText;

- (instancetype)init
{
	if ((self = [super init])) {
		_textProperties = [[UIListContentTextProperties alloc] init];
		_textProperties.font = [UIFont systemFontOfSize:17];
		_textProperties.color = [UIColor blackColor];
		_textProperties.alignment = NSTextAlignmentNatural;
		_secondaryTextProperties = [_textProperties copy];
		_secondaryTextProperties.color = [UIColor grayColor];
		_imageProperties = [[UIListContentImageProperties alloc] init];
		_layoutMargins = UIEdgeInsetsMake(listVerticalMargin, listMargin, listVerticalMargin, listMargin);
		_imageToTextPadding = listImagePadding;
		_textToSecondaryTextVerticalPadding = 2;
	}
	return self;
}

+ (instancetype)cellConfiguration { return [[self alloc] init]; }
+ (instancetype)sidebarCellConfiguration { return [[self alloc] init]; }

+ (instancetype)subtitleCellConfiguration
{
	UIListContentConfiguration *configuration = [[self alloc] init];
	configuration.secondaryTextProperties.font = [UIFont systemFontOfSize:12];
	return configuration;
}

+ (instancetype)valueCellConfiguration
{
	UIListContentConfiguration *configuration = [[self alloc] init];
	configuration.prefersSideBySideTextAndSecondaryText = YES;
	return configuration;
}

+ (instancetype)plainHeaderConfiguration
{
	UIListContentConfiguration *configuration = [[self alloc] init];
	configuration.textProperties.font = [UIFont boldSystemFontOfSize:17];
	return configuration;
}

+ (instancetype)groupedHeaderConfiguration
{
	UIListContentConfiguration *configuration = [[self alloc] init];
	configuration.textProperties.font = [UIFont systemFontOfSize:13];
	configuration.textProperties.color = [UIColor grayColor];
	return configuration;
}

- (UIListContentTextProperties *)textProperties { return _textProperties; }
- (UIListContentTextProperties *)secondaryTextProperties { return _secondaryTextProperties; }
- (UIListContentImageProperties *)imageProperties { return _imageProperties; }

- (id)copyWithZone:(NSZone *)zone
{
	UIListContentConfiguration *copy = [[[self class] allocWithZone:zone] init];
	copy->_text = [_text copy];
	copy->_attributedText = [_attributedText copy];
	copy->_secondaryText = [_secondaryText copy];
	copy->_image = _image;
	copy->_textProperties = [_textProperties copy];
	copy->_secondaryTextProperties = [_secondaryTextProperties copy];
	copy->_imageProperties = [_imageProperties copy];
	copy->_layoutMargins = _layoutMargins;
	copy->_imageToTextPadding = _imageToTextPadding;
	copy->_textToSecondaryTextVerticalPadding = _textToSecondaryTextVerticalPadding;
	copy->_prefersSideBySideTextAndSecondaryText = _prefersSideBySideTextAndSecondaryText;
	return copy;
}

- (UIView<UIContentView> *)makeContentView
{
	return [[UIListContentView alloc] initWithConfiguration:self];
}

/* The state does not change the appearance yet. */
- (instancetype)updatedConfigurationForState:(id)state
{
	return [self copy];
}

@end

@implementation UIListContentView {
	UIListContentConfiguration *_configuration;
	UILabel *_textLabel, *_secondaryLabel;
	UIImageView *_imageView;
}

- (instancetype)initWithConfiguration:(UIListContentConfiguration *)configuration
{
	if ((self = [super initWithFrame:CGRectZero])) {
		_textLabel = [[UILabel alloc] initWithFrame:CGRectZero];
		_secondaryLabel = [[UILabel alloc] initWithFrame:CGRectZero];
		_imageView = [[UIImageView alloc] initWithFrame:CGRectZero];
		[self addSubview:_imageView];
		[self addSubview:_textLabel];
		[self addSubview:_secondaryLabel];
		[self setConfiguration:configuration];
	}
	return self;
}

- (id<UIContentConfiguration>)configuration { return [_configuration copy]; }

static void applyText(UILabel *label, NSString *text, UIListContentTextProperties *properties)
{
	[label setFont:properties.font];
	[label setTextColor:properties.color];
	[label setTextAlignment:properties.alignment];
	[label setNumberOfLines:properties.numberOfLines];
	[label setText:text];
	[label setHidden:[text length] == 0];
}

- (void)setConfiguration:(id<UIContentConfiguration>)configuration
{
	_configuration = [(UIListContentConfiguration *)configuration copy];
	applyText(_textLabel, _configuration.attributedText ? [_configuration.attributedText string] : _configuration.text,
	          _configuration.textProperties);
	applyText(_secondaryLabel, _configuration.secondaryText, _configuration.secondaryTextProperties);
	[_imageView setImage:_configuration.image];
	[_imageView setHidden:_configuration.image == nil];
	[self setNeedsLayout];
	[[self superview] setNeedsLayout];
}

- (CGSize)_imageSize
{
	UIImage *image = _configuration.image;
	if (image == nil)
		return CGSizeZero;
	CGSize size = [image size], maximum = _configuration.imageProperties.maximumSize;
	CGFloat scale = 1;
	if (maximum.width > 0 && size.width > maximum.width)
		scale = maximum.width / size.width;
	if (maximum.height > 0 && size.height * scale > maximum.height)
		scale = maximum.height / size.height;
	return CGSizeMake(size.width * scale, size.height * scale);
}

- (void)layoutSubviews
{
	[super layoutSubviews];
	CGSize bounds = [self bounds].size;
	UIEdgeInsets margins = _configuration.layoutMargins;
	CGFloat x = margins.left;
	CGSize image = [self _imageSize];
	if (image.width > 0) {
		[_imageView setFrame:CGRectMake(x, (bounds.height - image.height) / 2, image.width, image.height)];
		x += image.width + _configuration.imageToTextPadding;
	}
	CGFloat width = MAX(0, bounds.width - x - margins.right);
	CGSize text = [_textLabel isHidden] ? CGSizeZero : [_textLabel sizeThatFits:CGSizeMake(width, 0)];
	CGSize secondary = [_secondaryLabel isHidden] ? CGSizeZero : [_secondaryLabel sizeThatFits:CGSizeMake(width, 0)];
	if (_configuration.prefersSideBySideTextAndSecondaryText) {
		[_textLabel setFrame:CGRectMake(x, 0, MIN(text.width, width), bounds.height)];
		[_secondaryLabel setFrame:CGRectMake(x + width - MIN(secondary.width, width), 0, MIN(secondary.width, width), bounds.height)];
		return;
	}
	CGFloat gap = text.height > 0 && secondary.height > 0 ? _configuration.textToSecondaryTextVerticalPadding : 0;
	CGFloat top = (bounds.height - text.height - gap - secondary.height) / 2;
	[_textLabel setFrame:CGRectMake(x, top, width, text.height)];
	[_secondaryLabel setFrame:CGRectMake(x, top + text.height + gap, width, secondary.height)];
}

- (CGSize)sizeThatFits:(CGSize)size
{
	UIEdgeInsets margins = _configuration.layoutMargins;
	CGSize image = [self _imageSize];
	CGFloat width = MAX(0, size.width - margins.left - margins.right
	                       - (image.width > 0 ? image.width + _configuration.imageToTextPadding : 0));
	CGFloat text = [_textLabel isHidden] ? 0 : [_textLabel sizeThatFits:CGSizeMake(width, 0)].height;
	CGFloat secondary = [_secondaryLabel isHidden] ? 0 : [_secondaryLabel sizeThatFits:CGSizeMake(width, 0)].height;
	CGFloat content = _configuration.prefersSideBySideTextAndSecondaryText ? MAX(text, secondary)
		: text + secondary + (text > 0 && secondary > 0 ? _configuration.textToSecondaryTextVerticalPadding : 0);
	content = MAX(content, image.height);
	return CGSizeMake(size.width, MAX(44, ceil(content) + margins.top + margins.bottom));
}

@end

@implementation UIBackgroundConfiguration
@synthesize backgroundColor = _backgroundColor, strokeColor = _strokeColor, strokeWidth = _strokeWidth;
@synthesize cornerRadius = _cornerRadius, backgroundInsets = _backgroundInsets, customView = _customView;
@synthesize shadowProperties = _shadowProperties;

static UIBackgroundConfiguration *background(Class cls, UIColor *color)
{
	UIBackgroundConfiguration *configuration = [[cls alloc] init];
	configuration.backgroundColor = color;
	return configuration;
}

+ (instancetype)clearConfiguration { return background(self, [UIColor clearColor]); }
+ (instancetype)listPlainCellConfiguration { return background(self, [UIColor whiteColor]); }
+ (instancetype)listGroupedCellConfiguration { return background(self, [UIColor whiteColor]); }
+ (instancetype)listSidebarCellConfiguration { return background(self, [UIColor clearColor]); }
+ (instancetype)listPlainHeaderFooterConfiguration { return background(self, [UIColor colorWithWhite:0.95 alpha:1]); }
+ (instancetype)listGroupedHeaderFooterConfiguration { return background(self, [UIColor clearColor]); }

- (id)copyWithZone:(NSZone *)zone
{
	UIBackgroundConfiguration *copy = [[[self class] allocWithZone:zone] init];
	copy.backgroundColor = _backgroundColor;
	copy.strokeColor = _strokeColor;
	copy.strokeWidth = _strokeWidth;
	copy.cornerRadius = _cornerRadius;
	copy.backgroundInsets = _backgroundInsets;
	copy.customView = _customView;
	copy.edgesAddingLayoutMarginsToBackgroundInsets = _edgesAddingLayoutMarginsToBackgroundInsets;
	copy.backgroundColorTransformer = _backgroundColorTransformer;
	copy.strokeColorTransformer = _strokeColorTransformer;
	copy.visualEffect = _visualEffect;
	copy.image = _image;
	copy.imageContentMode = _imageContentMode;
	copy.strokeOutset = _strokeOutset;
	copy->_shadowProperties = [_shadowProperties copy];
	return copy;
}

+ (instancetype)listCellConfiguration { return [self listPlainCellConfiguration]; }
+ (instancetype)listHeaderConfiguration { return [self listPlainHeaderFooterConfiguration]; }
+ (instancetype)listFooterConfiguration { return [self listPlainHeaderFooterConfiguration]; }
+ (instancetype)listSidebarHeaderConfiguration { return [self clearConfiguration]; }
+ (instancetype)listAccompaniedSidebarCellConfiguration { return [self listSidebarCellConfiguration]; }

/* The state does not change the background. */
- (instancetype)updatedConfigurationForState:(id)state { return [self copy]; }

- (UIColor *)resolvedBackgroundColorForTintColor:(UIColor *)tintColor
{
	UIColor *color = _backgroundColor ?: tintColor;
	return _backgroundColorTransformer != nil ? _backgroundColorTransformer(color) : color;
}

- (UIColor *)resolvedStrokeColorForTintColor:(UIColor *)tintColor
{
	UIColor *color = _strokeColor ?: tintColor;
	return _strokeColorTransformer != nil ? _strokeColorTransformer(color) : color;
}

- (UIShadowProperties *)shadowProperties
{
	if (_shadowProperties == nil)
		_shadowProperties = [[UIShadowProperties alloc] init];
	return _shadowProperties;
}

@end

#pragma mark - Accessories

@implementation UICellAccessory
@synthesize hidden = _hidden, reservedLayoutWidth = _reservedLayoutWidth, tintColor = _tintColor;

- (id)copyWithZone:(NSZone *)zone
{
	return self;
}

/* The view this accessory shows; nil for a kind with no appearance. */
- (UIView *)_view
{
	return nil;
}

- (UICellAccessoryPlacement)placement
{
	return UICellAccessoryPlacementTrailing;
}

@end

static UIView *glyphView(NSString *glyph, UIColor *color)
{
	UILabel *label = [[UILabel alloc] initWithFrame:CGRectMake(0, 0, 20, 22)];
	[label setText:glyph];
	[label setTextColor:color];
	[label setTextAlignment:NSTextAlignmentCenter];
	return label;
}

@implementation UICellAccessoryDisclosureIndicator
- (UIView *)_view { return glyphView(@"\u203a", [self tintColor] ?: [UIColor grayColor]); }
@end

@implementation UICellAccessoryCheckmark
- (UIView *)_view { return glyphView(@"\u2713", [self tintColor] ?: [UIColor blueColor]); }
@end

@implementation UICellAccessoryCustomView {
	UIView *_customView;
	UICellAccessoryPlacement _placement;
}

- (instancetype)initWithCustomView:(UIView *)view placement:(UICellAccessoryPlacement)placement
{
	if ((self = [super init])) {
		_customView = view;
		_placement = placement;
	}
	return self;
}

- (UIView *)customView { return _customView; }
- (UICellAccessoryPlacement)placement { return _placement; }
- (UIView *)_view { return _customView; }

@end

#pragma mark - Configurations on cells

static char contentKey, contentViewKey, backgroundKey;

/* Puts the configuration's content view in container, reusing it. */
static void setContent(UIView *cell, UIView *container, id<UIContentConfiguration> configuration)
{
	UIView<UIContentView> *view = objc_getAssociatedObject(cell, &contentViewKey);
	objc_setAssociatedObject(cell, &contentKey, [(id)configuration copy], OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	if (configuration == nil) {
		[view removeFromSuperview];
		objc_setAssociatedObject(cell, &contentViewKey, nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
		return;
	}
	if (view != nil && [view respondsToSelector:@selector(setConfiguration:)]
	    && [configuration isKindOfClass:[[view configuration] class]]) {
		[view setConfiguration:configuration];
	} else {
		[view removeFromSuperview];
		view = [configuration makeContentView];
		[view setFrame:[container bounds]];
		[view setAutoresizingMask:UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight];
		[container addSubview:view];
		objc_setAssociatedObject(cell, &contentViewKey, view, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	[cell setNeedsLayout];
}

static void setBackground(UIView *cell, UIBackgroundConfiguration *configuration)
{
	objc_setAssociatedObject(cell, &backgroundKey, configuration, OBJC_ASSOCIATION_COPY_NONATOMIC);
	CALayer *layer = [cell layer];
	[cell setBackgroundColor:configuration.backgroundColor];
	[layer setCornerRadius:configuration.cornerRadius];
	[layer setBorderWidth:configuration.strokeWidth];
	[layer setBorderColor:[configuration.strokeColor CGColor]];
}

@implementation UICollectionViewCell (UIContentConfiguration)

- (id<UIContentConfiguration>)contentConfiguration { return objc_getAssociatedObject(self, &contentKey); }
- (void)setContentConfiguration:(id<UIContentConfiguration>)configuration { setContent(self, [self contentView], configuration); }
- (UIBackgroundConfiguration *)backgroundConfiguration { return objc_getAssociatedObject(self, &backgroundKey); }
- (void)setBackgroundConfiguration:(UIBackgroundConfiguration *)configuration { setBackground(self, configuration); }

@end

@implementation UITableViewCell (UIContentConfiguration)

- (id<UIContentConfiguration>)contentConfiguration { return objc_getAssociatedObject(self, &contentKey); }
- (void)setContentConfiguration:(id<UIContentConfiguration>)configuration { setContent(self, [self contentView], configuration); }
- (UIBackgroundConfiguration *)backgroundConfiguration { return objc_getAssociatedObject(self, &backgroundKey); }
- (void)setBackgroundConfiguration:(UIBackgroundConfiguration *)configuration { setBackground(self, configuration); }
- (UIListContentConfiguration *)defaultContentConfiguration { return [UIListContentConfiguration cellConfiguration]; }

@end

#pragma mark - UICollectionViewListCell

@implementation UICollectionViewListCell {
	NSArray<UICellAccessory *> *_accessories;
	NSMutableArray<UIView *> *_accessoryViews;
}

@synthesize indentationLevel = _indentationLevel, indentationWidth = _indentationWidth;
@synthesize indentsAccessories = _indentsAccessories;

- (instancetype)initWithFrame:(CGRect)frame
{
	if ((self = [super initWithFrame:frame])) {
		_accessories = @[];
		_accessoryViews = [NSMutableArray array];
		_indentationWidth = 10;
		_indentsAccessories = YES;
	}
	return self;
}

- (NSArray<UICellAccessory *> *)accessories { return _accessories; }

- (void)setAccessories:(NSArray<UICellAccessory *> *)accessories
{
	_accessories = [accessories copy];
	[_accessoryViews makeObjectsPerformSelector:@selector(removeFromSuperview)];
	[_accessoryViews removeAllObjects];
	for (UICellAccessory *accessory in _accessories) {
		UIView *view = [accessory isHidden] ? nil : [accessory _view];
		if (view != nil) {
			[self addSubview:view];
			[_accessoryViews addObject:view];
		} else {
			[_accessoryViews addObject:[[UIView alloc] initWithFrame:CGRectZero]];
		}
	}
	[self setNeedsLayout];
}

- (UIListContentConfiguration *)defaultContentConfiguration
{
	return [UIListContentConfiguration cellConfiguration];
}

/* Leading accessories stand before the content view, trailing ones after. */
- (void)layoutSubviews
{
	[super layoutSubviews];
	CGSize size = [self bounds].size;
	CGFloat leading = _indentationLevel * _indentationWidth, trailing = size.width;
	for (NSUInteger i = 0; i < [_accessories count]; i++) {
		UIView *view = _accessoryViews[i];
		if ([view superview] != self)
			continue;
		CGSize fitting = [view bounds].size;
		CGFloat width = MAX(fitting.width, _accessories[i].reservedLayoutWidth);
		CGFloat y = (size.height - fitting.height) / 2;
		if ([_accessories[i] placement] == UICellAccessoryPlacementLeading) {
			[view setFrame:CGRectMake(leading + listMargin / 2, y, fitting.width, fitting.height)];
			leading += width + listMargin / 2;
		} else {
			trailing -= width + listMargin / 2;
			[view setFrame:CGRectMake(trailing, y, fitting.width, fitting.height)];
		}
	}
	[[self contentView] setFrame:CGRectMake(leading, 0, MAX(0, trailing - leading), size.height)];
}

/* A list cell is as tall as its content asks. */
- (CGSize)sizeThatFits:(CGSize)size
{
	UIView<UIContentView> *content = objc_getAssociatedObject(self, &contentViewKey);
	CGFloat height = content != nil ? [content sizeThatFits:size].height : 44;
	return CGSizeMake(size.width, MAX(height, 44));
}

- (void)prepareForReuse
{
	[super prepareForReuse];
	[self setAccessories:@[]];
}

@end
