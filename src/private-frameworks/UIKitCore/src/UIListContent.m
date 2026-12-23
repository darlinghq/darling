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
#import <QuartzCore/QuartzCore.h>
#import <objc/runtime.h>
#import "UIKitListsPrivate.h"

/* Margins and paddings are Darling's choices; UIKit documents none. */
static const CGFloat listMargin = 16;
static const CGFloat listVerticalMargin = 11;
static const CGFloat listImagePadding = 12;

const CGFloat UIListContentImageStandardDimension = CGFLOAT_MAX;

static UIColor *transformed(UIColor *color, UIConfigurationColorTransformer transformer)
{
	return transformer != nil ? transformer(color) : color;
}

@implementation UIListContentTextProperties
@synthesize font = _font, color = _color, colorTransformer = _colorTransformer, numberOfLines = _numberOfLines;
@synthesize alignment = _alignment, lineBreakMode = _lineBreakMode, transform = _transform;
@synthesize adjustsFontSizeToFitWidth = _adjustsFontSizeToFitWidth, minimumScaleFactor = _minimumScaleFactor;
@synthesize allowsDefaultTighteningForTruncation = _allowsDefaultTighteningForTruncation;
@synthesize adjustsFontForContentSizeCategory = _adjustsFontForContentSizeCategory;
@synthesize showsExpansionTextWhenTruncated = _showsExpansionTextWhenTruncated;

- (instancetype)init
{
	if ((self = [super init]))
		_lineBreakMode = NSLineBreakByTruncatingTail;
	return self;
}

- (UIColor *)resolvedColor
{
	return transformed(_color, _colorTransformer);
}

- (id)copyWithZone:(NSZone *)zone
{
	UIListContentTextProperties *copy = [[[self class] allocWithZone:zone] init];
	copy.font = _font;
	copy.color = _color;
	copy.colorTransformer = _colorTransformer;
	copy.numberOfLines = _numberOfLines;
	copy.alignment = _alignment;
	copy.lineBreakMode = _lineBreakMode;
	copy.transform = _transform;
	copy.adjustsFontSizeToFitWidth = _adjustsFontSizeToFitWidth;
	copy.minimumScaleFactor = _minimumScaleFactor;
	copy.allowsDefaultTighteningForTruncation = _allowsDefaultTighteningForTruncation;
	copy.adjustsFontForContentSizeCategory = _adjustsFontForContentSizeCategory;
	copy.showsExpansionTextWhenTruncated = _showsExpansionTextWhenTruncated;
	return copy;
}

+ (BOOL)supportsSecureCoding { return YES; }

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [self init])) {
		_numberOfLines = [coder decodeIntegerForKey:@"numberOfLines"];
		_alignment = [coder decodeIntegerForKey:@"alignment"];
		_transform = [coder decodeIntegerForKey:@"transform"];
	}
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeInteger:_numberOfLines forKey:@"numberOfLines"];
	[coder encodeInteger:_alignment forKey:@"alignment"];
	[coder encodeInteger:_transform forKey:@"transform"];
}

@end

@implementation UIListContentImageProperties
@synthesize preferredSymbolConfiguration = _preferredSymbolConfiguration, tintColor = _tintColor;
@synthesize tintColorTransformer = _tintColorTransformer, cornerRadius = _cornerRadius, maximumSize = _maximumSize;
@synthesize reservedLayoutSize = _reservedLayoutSize, accessibilityIgnoresInvertColors = _accessibilityIgnoresInvertColors;
@synthesize strokeWidth = _strokeWidth, strokeColor = _strokeColor, strokeColorTransformer = _strokeColorTransformer;

- (UIColor *)resolvedTintColorForTintColor:(UIColor *)tintColor
{
	return transformed(_tintColor ?: tintColor, _tintColorTransformer);
}

- (UIColor *)resolvedStrokeColorForTintColor:(UIColor *)tintColor
{
	return transformed(_strokeColor ?: tintColor, _strokeColorTransformer);
}

- (id)copyWithZone:(NSZone *)zone
{
	UIListContentImageProperties *copy = [[[self class] allocWithZone:zone] init];
	copy.preferredSymbolConfiguration = _preferredSymbolConfiguration;
	copy.tintColor = _tintColor;
	copy.tintColorTransformer = _tintColorTransformer;
	copy.cornerRadius = _cornerRadius;
	copy.maximumSize = _maximumSize;
	copy.reservedLayoutSize = _reservedLayoutSize;
	copy.accessibilityIgnoresInvertColors = _accessibilityIgnoresInvertColors;
	copy.strokeWidth = _strokeWidth;
	copy.strokeColor = _strokeColor;
	copy.strokeColorTransformer = _strokeColorTransformer;
	return copy;
}

+ (BOOL)supportsSecureCoding { return YES; }

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [self init])) {
		_cornerRadius = [coder decodeDoubleForKey:@"cornerRadius"];
		_strokeWidth = [coder decodeDoubleForKey:@"strokeWidth"];
	}
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeDouble:_cornerRadius forKey:@"cornerRadius"];
	[coder encodeDouble:_strokeWidth forKey:@"strokeWidth"];
}

@end

@implementation UIListContentConfiguration {
	UIListContentTextProperties *_textProperties, *_secondaryTextProperties;
	UIListContentImageProperties *_imageProperties;
}

@synthesize text = _text, attributedText = _attributedText, secondaryText = _secondaryText;
@synthesize secondaryAttributedText = _secondaryAttributedText, image = _image;
@synthesize axesPreservingSuperviewLayoutMargins = _axesPreservingSuperviewLayoutMargins;
@synthesize directionalLayoutMargins = _directionalLayoutMargins, imageToTextPadding = _imageToTextPadding;
@synthesize textToSecondaryTextHorizontalPadding = _textToSecondaryTextHorizontalPadding;
@synthesize textToSecondaryTextVerticalPadding = _textToSecondaryTextVerticalPadding;
@synthesize prefersSideBySideTextAndSecondaryText = _prefersSideBySideTextAndSecondaryText;
@synthesize alpha = _alpha;

- (instancetype)init
{
	if ((self = [super init])) {
		_textProperties = [[UIListContentTextProperties alloc] init];
		_textProperties.font = [UIFont systemFontOfSize:17];
		_textProperties.color = [UIColor blackColor];
		_secondaryTextProperties = [_textProperties copy];
		_secondaryTextProperties.color = [UIColor grayColor];
		_imageProperties = [[UIListContentImageProperties alloc] init];
		_directionalLayoutMargins = NSDirectionalEdgeInsetsMake(listVerticalMargin, listMargin, listVerticalMargin, listMargin);
		_imageToTextPadding = listImagePadding;
		_textToSecondaryTextHorizontalPadding = listImagePadding;
		_textToSecondaryTextVerticalPadding = 2;
		_axesPreservingSuperviewLayoutMargins = 1; /* horizontal */
		_alpha = 1;
	}
	return self;
}

/* A configuration whose primary text has a font and color of its own. */
static UIListContentConfiguration *styled(Class cls, UIFont *font, UIColor *color)
{
	UIListContentConfiguration *configuration = [[cls alloc] init];
	configuration.textProperties.font = font;
	if (color != nil)
		configuration.textProperties.color = color;
	return configuration;
}

+ (instancetype)cellConfiguration { return [[self alloc] init]; }
+ (instancetype)sidebarCellConfiguration { return [[self alloc] init]; }
+ (instancetype)accompaniedSidebarCellConfiguration { return [[self alloc] init]; }

+ (instancetype)subtitleCellConfiguration
{
	UIListContentConfiguration *configuration = [[self alloc] init];
	configuration.secondaryTextProperties.font = [UIFont systemFontOfSize:12];
	return configuration;
}

+ (instancetype)sidebarSubtitleCellConfiguration { return [self subtitleCellConfiguration]; }
+ (instancetype)accompaniedSidebarSubtitleCellConfiguration { return [self subtitleCellConfiguration]; }

+ (instancetype)valueCellConfiguration
{
	UIListContentConfiguration *configuration = [[self alloc] init];
	configuration.prefersSideBySideTextAndSecondaryText = YES;
	return configuration;
}

+ (instancetype)plainHeaderConfiguration { return styled(self, [UIFont boldSystemFontOfSize:17], nil); }
+ (instancetype)headerConfiguration { return [self plainHeaderConfiguration]; }
+ (instancetype)sidebarHeaderConfiguration { return styled(self, [UIFont boldSystemFontOfSize:17], nil); }
+ (instancetype)plainFooterConfiguration { return styled(self, [UIFont systemFontOfSize:13], [UIColor grayColor]); }
+ (instancetype)footerConfiguration { return [self plainFooterConfiguration]; }
+ (instancetype)groupedHeaderConfiguration { return styled(self, [UIFont systemFontOfSize:13], [UIColor grayColor]); }
+ (instancetype)groupedFooterConfiguration { return styled(self, [UIFont systemFontOfSize:13], [UIColor grayColor]); }
+ (instancetype)prominentInsetGroupedHeaderConfiguration { return styled(self, [UIFont boldSystemFontOfSize:20], nil); }
+ (instancetype)extraProminentInsetGroupedHeaderConfiguration { return styled(self, [UIFont boldSystemFontOfSize:24], nil); }

- (UIListContentTextProperties *)textProperties { return _textProperties; }
- (UIListContentTextProperties *)secondaryTextProperties { return _secondaryTextProperties; }
- (UIListContentImageProperties *)imageProperties { return _imageProperties; }

- (id)copyWithZone:(NSZone *)zone
{
	UIListContentConfiguration *copy = [[[self class] allocWithZone:zone] init];
	copy->_text = [_text copy];
	copy->_attributedText = [_attributedText copy];
	copy->_secondaryText = [_secondaryText copy];
	copy->_secondaryAttributedText = [_secondaryAttributedText copy];
	copy->_image = _image;
	copy->_textProperties = [_textProperties copy];
	copy->_secondaryTextProperties = [_secondaryTextProperties copy];
	copy->_imageProperties = [_imageProperties copy];
	copy->_axesPreservingSuperviewLayoutMargins = _axesPreservingSuperviewLayoutMargins;
	copy->_directionalLayoutMargins = _directionalLayoutMargins;
	copy->_imageToTextPadding = _imageToTextPadding;
	copy->_textToSecondaryTextHorizontalPadding = _textToSecondaryTextHorizontalPadding;
	copy->_textToSecondaryTextVerticalPadding = _textToSecondaryTextVerticalPadding;
	copy->_prefersSideBySideTextAndSecondaryText = _prefersSideBySideTextAndSecondaryText;
	copy->_alpha = _alpha;
	return copy;
}

+ (BOOL)supportsSecureCoding { return YES; }

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [self init])) {
		_text = [[coder decodeObjectOfClass:[NSString class] forKey:@"text"] copy];
		_secondaryText = [[coder decodeObjectOfClass:[NSString class] forKey:@"secondaryText"] copy];
	}
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject:_text forKey:@"text"];
	[coder encodeObject:_secondaryText forKey:@"secondaryText"];
}

- (UIView<UIContentView> *)makeContentView
{
	return [[UIListContentView alloc] initWithConfiguration:self];
}

/* A disabled cell's content is dimmed.  Selection is drawn by the background. */
- (instancetype)updatedConfigurationForState:(id<UIConfigurationState>)state
{
	UIListContentConfiguration *updated = [self copy];
	if ([state isKindOfClass:[UIViewConfigurationState class]] && [(UIViewConfigurationState *)state isDisabled])
		updated.alpha = _alpha * 0.5;
	return updated;
}

@end

@implementation UIListContentView {
	UIListContentConfiguration *_configuration;
	UILabel *_textLabel, *_secondaryLabel;
	UIImageView *_imageView;
	UILayoutGuide *_textGuide, *_secondaryGuide, *_imageGuide;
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

- (BOOL)supportsConfiguration:(id<UIContentConfiguration>)configuration
{
	return [(id)configuration isKindOfClass:[UIListContentConfiguration class]];
}

/* A guide pinned to one of the content views, made when asked for. */
- (UILayoutGuide *)_guide:(UILayoutGuide * __strong *)guide view:(UIView *)view
{
	if ([view isHidden])
		return nil;
	if (*guide == nil) {
		*guide = [[UILayoutGuide alloc] init];
		[self addLayoutGuide:*guide];
		[NSLayoutConstraint activateConstraints:@[
			[(*guide).leadingAnchor constraintEqualToAnchor:view.leadingAnchor],
			[(*guide).trailingAnchor constraintEqualToAnchor:view.trailingAnchor],
			[(*guide).topAnchor constraintEqualToAnchor:view.topAnchor],
			[(*guide).bottomAnchor constraintEqualToAnchor:view.bottomAnchor],
		]];
	}
	return *guide;
}

- (UILayoutGuide *)textLayoutGuide { return [self _guide:&_textGuide view:_textLabel]; }
- (UILayoutGuide *)secondaryTextLayoutGuide { return [self _guide:&_secondaryGuide view:_secondaryLabel]; }
- (UILayoutGuide *)imageLayoutGuide { return [self _guide:&_imageGuide view:_imageView]; }

static NSString *transformedText(NSString *text, UIListContentTextTransform transform)
{
	switch (transform) {
	case UIListContentTextTransformUppercase: return [text localizedUppercaseString];
	case UIListContentTextTransformLowercase: return [text localizedLowercaseString];
	case UIListContentTextTransformCapitalized: return [text localizedCapitalizedString];
	default: return text;
	}
}

static void applyText(UILabel *label, NSString *text, NSAttributedString *attributed, UIListContentTextProperties *properties)
{
	[label setFont:properties.font];
	[label setTextColor:[properties resolvedColor]];
	[label setTextAlignment:properties.alignment == UIListContentTextAlignmentCenter ? NSTextAlignmentCenter
		: properties.alignment == UIListContentTextAlignmentJustified ? NSTextAlignmentJustified : NSTextAlignmentNatural];
	[label setNumberOfLines:properties.numberOfLines];
	[label setLineBreakMode:properties.lineBreakMode];
	[label setText:transformedText(attributed != nil ? [attributed string] : text, properties.transform)];
	/* UILabel draws plain text: an attributed string shows without its attributes. */
	[label setHidden:[[label text] length] == 0];
}

- (void)setConfiguration:(id<UIContentConfiguration>)configuration
{
	_configuration = [(UIListContentConfiguration *)configuration copy];
	applyText(_textLabel, _configuration.text, _configuration.attributedText, _configuration.textProperties);
	applyText(_secondaryLabel, _configuration.secondaryText, _configuration.secondaryAttributedText,
	          _configuration.secondaryTextProperties);
	UIImage *image = _configuration.image;
	UIListContentImageProperties *properties = _configuration.imageProperties;
	if (image != nil && properties.preferredSymbolConfiguration != nil)
		image = [image imageByApplyingSymbolConfiguration:properties.preferredSymbolConfiguration] ?: image;
	[_imageView setImage:image];
	[_imageView setTintColor:[properties resolvedTintColorForTintColor:[self tintColor]]];
	[_imageView setHidden:image == nil];
	CALayer *layer = [_imageView layer];
	[layer setCornerRadius:properties.cornerRadius];
	[layer setMasksToBounds:properties.cornerRadius > 0];
	[layer setBorderWidth:properties.strokeWidth];
	[layer setBorderColor:[[properties resolvedStrokeColorForTintColor:[self tintColor]] CGColor]];
	[self setAlpha:_configuration.alpha];
	[self setNeedsLayout];
	[[self superview] setNeedsLayout];
}

- (CGSize)_imageSize
{
	UIImage *image = [_imageView image];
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

/* The width the image column takes, including a reserved width. */
- (CGFloat)_imageColumn
{
	CGFloat reserved = _configuration.imageProperties.reservedLayoutSize.width;
	CGFloat width = [self _imageSize].width;
	if (reserved > 0 && reserved != UIListContentImageStandardDimension)
		return reserved;
	return width;
}

- (void)layoutSubviews
{
	[super layoutSubviews];
	CGSize bounds = [self bounds].size;
	NSDirectionalEdgeInsets margins = _configuration.directionalLayoutMargins;
	CGFloat x = margins.leading;
	CGSize image = [self _imageSize];
	CGFloat column = [self _imageColumn];
	if (column > 0) {
		[_imageView setFrame:CGRectMake(x + (column - image.width) / 2, (bounds.height - image.height) / 2,
		                                image.width, image.height)];
		x += column + _configuration.imageToTextPadding;
	}
	CGFloat width = MAX(0, bounds.width - x - margins.trailing);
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
	NSDirectionalEdgeInsets margins = _configuration.directionalLayoutMargins;
	CGFloat column = [self _imageColumn];
	CGFloat width = MAX(0, size.width - margins.leading - margins.trailing
	                       - (column > 0 ? column + _configuration.imageToTextPadding : 0));
	CGFloat text = [_textLabel isHidden] ? 0 : [_textLabel sizeThatFits:CGSizeMake(width, 0)].height;
	CGFloat secondary = [_secondaryLabel isHidden] ? 0 : [_secondaryLabel sizeThatFits:CGSizeMake(width, 0)].height;
	CGFloat content = _configuration.prefersSideBySideTextAndSecondaryText ? MAX(text, secondary)
		: text + secondary + (text > 0 && secondary > 0 ? _configuration.textToSecondaryTextVerticalPadding : 0);
	content = MAX(content, [self _imageSize].height);
	return CGSizeMake(size.width, MAX(44, ceil(content) + margins.top + margins.bottom));
}

@end

@implementation UIShadowProperties

@synthesize color = _color, opacity = _opacity, radius = _radius, offset = _offset, path = _path;

- (instancetype)init
{
	if ((self = [super init]))
		_color = [UIColor blackColor];
	return self;
}

- (id)copyWithZone:(NSZone *)zone
{
	UIShadowProperties *copy = [[[self class] alloc] init];
	copy.color = _color;
	copy.opacity = _opacity;
	copy.radius = _radius;
	copy.offset = _offset;
	copy.path = _path;
	return copy;
}

+ (BOOL)supportsSecureCoding { return YES; }

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject:_color forKey:@"color"];
	[coder encodeDouble:_opacity forKey:@"opacity"];
	[coder encodeDouble:_radius forKey:@"radius"];
	[coder encodeDouble:_offset.width forKey:@"offsetWidth"];
	[coder encodeDouble:_offset.height forKey:@"offsetHeight"];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [self init])) {
		_color = [coder decodeObjectOfClass:[UIColor class] forKey:@"color"] ?: _color;
		_opacity = [coder decodeDoubleForKey:@"opacity"];
		_radius = [coder decodeDoubleForKey:@"radius"];
		_offset = CGSizeMake([coder decodeDoubleForKey:@"offsetWidth"], [coder decodeDoubleForKey:@"offsetHeight"]);
	}
	return self;
}

@end

@implementation UIBackgroundConfiguration {
	UIShadowProperties *_shadow;
}

- (UIShadowProperties *)shadowProperties
{
	if (_shadow == nil)
		_shadow = [[UIShadowProperties alloc] init];
	return _shadow;
}
@synthesize customView = _customView, cornerRadius = _cornerRadius, backgroundInsets = _backgroundInsets;
@synthesize edgesAddingLayoutMarginsToBackgroundInsets = _edgesAddingLayoutMarginsToBackgroundInsets;
@synthesize backgroundColor = _backgroundColor, backgroundColorTransformer = _backgroundColorTransformer;
@synthesize visualEffect = _visualEffect, image = _image, imageContentMode = _imageContentMode;
@synthesize strokeColor = _strokeColor, strokeColorTransformer = _strokeColorTransformer;
@synthesize strokeWidth = _strokeWidth, strokeOutset = _strokeOutset;

- (instancetype)init
{
	if ((self = [super init]))
		_imageContentMode = UIViewContentModeScaleToFill;
	return self;
}

static UIBackgroundConfiguration *background(Class cls, UIColor *color)
{
	UIBackgroundConfiguration *configuration = [[cls alloc] init];
	configuration.backgroundColor = color;
	return configuration;
}

+ (instancetype)clearConfiguration { return background(self, [UIColor clearColor]); }
+ (instancetype)listCellConfiguration { return background(self, [UIColor whiteColor]); }
+ (instancetype)listPlainCellConfiguration { return background(self, [UIColor whiteColor]); }
+ (instancetype)listGroupedCellConfiguration { return background(self, [UIColor whiteColor]); }
+ (instancetype)listSidebarCellConfiguration { return background(self, [UIColor clearColor]); }
+ (instancetype)listAccompaniedSidebarCellConfiguration { return background(self, [UIColor clearColor]); }
+ (instancetype)listHeaderConfiguration { return background(self, [UIColor clearColor]); }
+ (instancetype)listFooterConfiguration { return background(self, [UIColor clearColor]); }
+ (instancetype)listPlainHeaderFooterConfiguration { return background(self, [UIColor colorWithWhite:0.95 alpha:1]); }
+ (instancetype)listGroupedHeaderFooterConfiguration { return background(self, [UIColor clearColor]); }
+ (instancetype)listSidebarHeaderConfiguration { return background(self, [UIColor clearColor]); }

/* Highlighted and selected cells are tinted gray, as the classic selected
 * background is. */
- (instancetype)updatedConfigurationForState:(id<UIConfigurationState>)state
{
	UIBackgroundConfiguration *updated = [self copy];
	if ([state isKindOfClass:[UIViewConfigurationState class]]) {
		UIViewConfigurationState *view = (UIViewConfigurationState *)state;
		if (view.highlighted || view.selected)
			updated.backgroundColor = [UIColor colorWithWhite:0.82 alpha:1];
	}
	return updated;
}

- (UIColor *)resolvedBackgroundColorForTintColor:(UIColor *)tintColor
{
	return transformed(_backgroundColor ?: tintColor, _backgroundColorTransformer);
}

- (UIColor *)resolvedStrokeColorForTintColor:(UIColor *)tintColor
{
	return transformed(_strokeColor ?: tintColor, _strokeColorTransformer);
}

- (id)copyWithZone:(NSZone *)zone
{
	UIBackgroundConfiguration *copy = [[[self class] allocWithZone:zone] init];
	copy.customView = _customView;
	copy.cornerRadius = _cornerRadius;
	copy.backgroundInsets = _backgroundInsets;
	copy.edgesAddingLayoutMarginsToBackgroundInsets = _edgesAddingLayoutMarginsToBackgroundInsets;
	copy.backgroundColor = _backgroundColor;
	copy.backgroundColorTransformer = _backgroundColorTransformer;
	copy.visualEffect = _visualEffect;
	copy.image = _image;
	copy.imageContentMode = _imageContentMode;
	copy.strokeColor = _strokeColor;
	copy.strokeColorTransformer = _strokeColorTransformer;
	copy.strokeWidth = _strokeWidth;
	copy.strokeOutset = _strokeOutset;
	if (_shadow != nil)
		copy->_shadow = [_shadow copy];
	return copy;
}

+ (BOOL)supportsSecureCoding { return YES; }

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [self init])) {
		_cornerRadius = [coder decodeDoubleForKey:@"cornerRadius"];
		_strokeWidth = [coder decodeDoubleForKey:@"strokeWidth"];
		_strokeOutset = [coder decodeDoubleForKey:@"strokeOutset"];
	}
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeDouble:_cornerRadius forKey:@"cornerRadius"];
	[coder encodeDouble:_strokeWidth forKey:@"strokeWidth"];
	[coder encodeDouble:_strokeOutset forKey:@"strokeOutset"];
}

@end

#pragma mark - Configurations on cells

static char contentKey, contentViewKey, backgroundKey, backgroundViewKey, backgroundInsetsKey;

/* Puts the configuration's content view in container, reusing it. */
void _UIKitSetContentConfiguration(UIView *cell, UIView *container, id<UIContentConfiguration> configuration)
{
	UIView<UIContentView> *view = objc_getAssociatedObject(cell, &contentViewKey);
	objc_setAssociatedObject(cell, &contentKey, [(id)configuration copy], OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	if (configuration == nil) {
		[view removeFromSuperview];
		objc_setAssociatedObject(cell, &contentViewKey, nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
		return;
	}
	if (view != nil && [view respondsToSelector:@selector(supportsConfiguration:)]
	    ? [view supportsConfiguration:configuration]
	    : view != nil && [(id)configuration isKindOfClass:[(id)[view configuration] class]]) {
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

id<UIContentConfiguration> _UIKitContentConfiguration(UIView *cell)
{
	return objc_getAssociatedObject(cell, &contentKey);
}

UIView *_UIKitContentView(UIView *cell)
{
	return objc_getAssociatedObject(cell, &contentViewKey);
}

/* Stores the configuration the client set and draws it. */
void _UIKitSetBackgroundConfiguration(UIView *cell, UIBackgroundConfiguration *configuration)
{
	objc_setAssociatedObject(cell, &backgroundKey, configuration, OBJC_ASSOCIATION_COPY_NONATOMIC);
	_UIKitRenderBackground(cell, configuration);
}

/* The view behind a cell's content that draws a background configuration.  The
 * stored configuration is not touched, so that a state's variant does not
 * compound. */
void _UIKitRenderBackground(UIView *cell, UIBackgroundConfiguration *configuration)
{
	UIView *view = objc_getAssociatedObject(cell, &backgroundViewKey);
	[view removeFromSuperview];
	view = nil;
	if (configuration != nil) {
		view = configuration.customView;
		if (view == nil) {
			view = configuration.visualEffect != nil ? [[UIVisualEffectView alloc] initWithEffect:configuration.visualEffect]
			                                         : [[UIView alloc] initWithFrame:CGRectZero];
			[view setBackgroundColor:[configuration resolvedBackgroundColorForTintColor:[cell tintColor]]];
			if (configuration.image != nil) {
				UIImageView *image = [[UIImageView alloc] initWithFrame:[view bounds]];
				[image setImage:configuration.image];
				[image setContentMode:configuration.imageContentMode];
				[image setAutoresizingMask:UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight];
				[view addSubview:image];
			}
		}
		CALayer *layer = [view layer];
		[layer setCornerRadius:configuration.cornerRadius];
		[layer setMasksToBounds:configuration.cornerRadius > 0];
		[layer setBorderWidth:configuration.strokeWidth];
		[layer setBorderColor:[[configuration resolvedStrokeColorForTintColor:[cell tintColor]] CGColor]];
		[view setUserInteractionEnabled:NO];
		[cell insertSubview:view atIndex:0];
		[cell setBackgroundColor:[UIColor clearColor]];
	}
	objc_setAssociatedObject(cell, &backgroundViewKey, view, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	objc_setAssociatedObject(cell, &backgroundInsetsKey, configuration == nil ? nil
		: [NSValue valueWithBytes:&(NSDirectionalEdgeInsets){ configuration.backgroundInsets.top, configuration.backgroundInsets.leading,
		   configuration.backgroundInsets.bottom, configuration.backgroundInsets.trailing } objCType:@encode(NSDirectionalEdgeInsets)],
		OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	_UIKitLayoutBackground(cell);
}

void _UIKitLayoutBackground(UIView *cell)
{
	UIView *view = objc_getAssociatedObject(cell, &backgroundViewKey);
	if (view == nil)
		return;
	NSDirectionalEdgeInsets inset = NSDirectionalEdgeInsetsZero;
	[(NSValue *)objc_getAssociatedObject(cell, &backgroundInsetsKey) getValue:&inset];
	CGRect bounds = [cell bounds];
	[view setFrame:CGRectMake(inset.leading, inset.top, MAX(0, bounds.size.width - inset.leading - inset.trailing),
	                          MAX(0, bounds.size.height - inset.top - inset.bottom))];
}

UIBackgroundConfiguration *_UIKitBackgroundConfiguration(UIView *cell)
{
	return objc_getAssociatedObject(cell, &backgroundKey);
}

#pragma mark - UICollectionViewListCell

@implementation UICollectionViewListCell {
	NSArray<UICellAccessory *> *_accessories;
	NSMutableArray<UIView *> *_accessoryViews;
	UILayoutGuide *_separatorGuide;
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

/* Accessories of one kind appear once, custom views excepted. */
- (void)setAccessories:(NSArray<UICellAccessory *> *)accessories
{
	NSMutableSet *classes = [NSMutableSet set];
	for (UICellAccessory *each in accessories) {
		if (![each isKindOfClass:[UICellAccessoryCustomView class]] && [classes containsObject:[each class]])
			[NSException raise:NSInternalInconsistencyException
			            format:@"a cell cannot have two accessories of class %@", [each class]];
		[classes addObject:[each class]];
	}
	_accessories = [accessories copy];
	[self _updateAccessories];
}

/* Shows the accessories that apply in the cell's current editing state. */
- (void)_updateAccessories
{
	[_accessoryViews makeObjectsPerformSelector:@selector(removeFromSuperview)];
	[_accessoryViews removeAllObjects];
	BOOL editing = [self _isEditing];
	for (UICellAccessory *accessory in _accessories) {
		UIView *view = [accessory _isDisplayedWhenEditing:editing] ? [accessory _viewForCell:self] : nil;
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

/* The separator starts under the leading edge of the content's text. */
- (UILayoutGuide *)separatorLayoutGuide
{
	if (_separatorGuide == nil) {
		_separatorGuide = [[UILayoutGuide alloc] init];
		[self addLayoutGuide:_separatorGuide];
		[NSLayoutConstraint activateConstraints:@[
			[_separatorGuide.leadingAnchor constraintEqualToAnchor:[self contentView].leadingAnchor constant:listMargin],
			[_separatorGuide.trailingAnchor constraintEqualToAnchor:self.trailingAnchor],
			[_separatorGuide.bottomAnchor constraintEqualToAnchor:self.bottomAnchor],
			[_separatorGuide.heightAnchor constraintEqualToConstant:0.5],
		]];
	}
	return _separatorGuide;
}

/* Leading accessories stand before the content view, trailing ones after. */
- (void)layoutSubviews
{
	[super layoutSubviews];
	_UIKitLayoutBackground(self);
	CGSize size = [self bounds].size;
	CGFloat indent = _indentationLevel * _indentationWidth;
	CGFloat leading = _indentsAccessories ? indent : 0, trailing = size.width;
	NSArray<NSNumber *> *order = _UIKitAccessoryOrder(_accessories);
	for (NSNumber *number in order) {
		NSUInteger i = [number unsignedIntegerValue];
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
	if (!_indentsAccessories)
		leading += indent;
	[[self contentView] setFrame:CGRectMake(leading, 0, MAX(0, trailing - leading), size.height)];
}

/* A list cell is as tall as its content asks. */
- (CGSize)sizeThatFits:(CGSize)size
{
	UIView *content = _UIKitContentView(self);
	CGFloat height = content != nil ? [content sizeThatFits:size].height : 44;
	return CGSizeMake(size.width, MAX(height, 44));
}

- (void)prepareForReuse
{
	[super prepareForReuse];
	[self setAccessories:@[]];
}

@end
