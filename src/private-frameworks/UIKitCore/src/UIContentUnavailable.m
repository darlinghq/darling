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
/* The empty, loading and search states shown in place of content: the image,
 * texts and buttons centred in a column.  The defaults were read with public API on macOS 26.7.3 (Mac Catalyst).
 * Known difference: there, updating a loading configuration for a state removes its text. */
#import "UIKitPrivate.h"
#import <UIKit/UIContentUnavailable.h>
#import <UIKit/UIViewExtras.h>
#import <UIKit/UITraits.h>
#import <UIKit/UIActivityIndicatorView.h>
#import <UIKit/UIImageExtras.h>
#import <QuartzCore/QuartzCore.h>

@implementation UIContentUnavailableConfigurationState {
	NSMutableDictionary *_custom;
}

- (instancetype)initWithTraitCollection:(UITraitCollection *)traits
{
	if ((self = [super init]))
		_traitCollection = traits;
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super init])) {
		_traitCollection = [UITraitCollection currentTraitCollection];
		_searchText = [coder decodeObjectOfClass:[NSString class] forKey:@"searchText"];
	}
	return self;
}

+ (BOOL)supportsSecureCoding { return YES; }
- (void)encodeWithCoder:(NSCoder *)coder { [coder encodeObject:_searchText forKey:@"searchText"]; }

- (id)copyWithZone:(NSZone *)zone
{
	UIContentUnavailableConfigurationState *copy = [[[self class] allocWithZone:zone] initWithTraitCollection:_traitCollection];
	copy.searchText = _searchText;
	copy->_custom = [_custom mutableCopy];
	return copy;
}

- (id)customStateForKey:(UIConfigurationStateCustomKey)key { return _custom[key]; }
- (void)setCustomState:(id)state forKey:(UIConfigurationStateCustomKey)key
{
	if (_custom == nil)
		_custom = [NSMutableDictionary dictionary];
	if (state != nil)
		_custom[key] = state;
	else
		[_custom removeObjectForKey:key];
}
- (id)objectForKeyedSubscript:(UIConfigurationStateCustomKey)key { return [self customStateForKey:key]; }
- (void)setObject:(id)object forKeyedSubscript:(UIConfigurationStateCustomKey)key { [self setCustomState:object forKey:key]; }

@end

@implementation UIContentUnavailableImageProperties
+ (BOOL)supportsSecureCoding { return YES; }
- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super init])) {
		_cornerRadius = [coder decodeDoubleForKey:@"cornerRadius"];
		_maximumSize = CGSizeMake([coder decodeDoubleForKey:@"width"], [coder decodeDoubleForKey:@"height"]);
	}
	return self;
}
- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeDouble:_cornerRadius forKey:@"cornerRadius"];
	[coder encodeDouble:_maximumSize.width forKey:@"width"];
	[coder encodeDouble:_maximumSize.height forKey:@"height"];
}
- (id)copyWithZone:(NSZone *)zone
{
	UIContentUnavailableImageProperties *copy = [[[self class] allocWithZone:zone] init];
	copy.preferredSymbolConfiguration = _preferredSymbolConfiguration;
	copy.tintColor = _tintColor;
	copy.cornerRadius = _cornerRadius;
	copy.maximumSize = _maximumSize;
	copy.accessibilityIgnoresInvertColors = _accessibilityIgnoresInvertColors;
	return copy;
}
@end

@implementation UIContentUnavailableTextProperties
+ (BOOL)supportsSecureCoding { return YES; }
- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super init])) {
		_numberOfLines = [coder decodeIntegerForKey:@"numberOfLines"];
		_lineBreakMode = [coder decodeIntegerForKey:@"lineBreakMode"];
	}
	return self;
}
- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeInteger:_numberOfLines forKey:@"numberOfLines"];
	[coder encodeInteger:_lineBreakMode forKey:@"lineBreakMode"];
}
- (id)copyWithZone:(NSZone *)zone
{
	UIContentUnavailableTextProperties *copy = [[[self class] allocWithZone:zone] init];
	copy.font = _font;
	copy.color = _color;
	copy.lineBreakMode = _lineBreakMode;
	copy.numberOfLines = _numberOfLines;
	copy.adjustsFontSizeToFitWidth = _adjustsFontSizeToFitWidth;
	copy.minimumScaleFactor = _minimumScaleFactor;
	copy.allowsDefaultTighteningForTruncation = _allowsDefaultTighteningForTruncation;
	return copy;
}
@end

@implementation UIContentUnavailableButtonProperties
+ (BOOL)supportsSecureCoding { return YES; }
- (instancetype)init
{
	if ((self = [super init]))
		_enabled = YES;
	return self;
}
- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [self init])) {
		_enabled = [coder decodeBoolForKey:@"enabled"];
		_role = [coder decodeIntegerForKey:@"role"];
	}
	return self;
}
- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeBool:_enabled forKey:@"enabled"];
	[coder encodeInteger:_role forKey:@"role"];
}
- (id)copyWithZone:(NSZone *)zone
{
	UIContentUnavailableButtonProperties *copy = [[[self class] allocWithZone:zone] init];
	copy.primaryAction = _primaryAction;
	copy.menu = _menu;
	copy.enabled = _enabled;
	copy.role = _role;
	return copy;
}
@end

typedef NS_ENUM(NSInteger, DarlingUnavailableKind) {
	DarlingUnavailableEmpty,
	DarlingUnavailableLoading,
	DarlingUnavailableSearch,
};

@implementation UIContentUnavailableConfiguration {
	@public
	DarlingUnavailableKind _kind;
}

- (instancetype)_initWithKind:(DarlingUnavailableKind)kind
{
	if ((self = [super init])) {
		_kind = kind;
		_imageProperties = [[UIContentUnavailableImageProperties alloc] init];
		_imageProperties.tintColor = [UIColor secondaryLabelColor];
		_imageProperties.preferredSymbolConfiguration = [UIImageSymbolConfiguration configurationWithPointSize:48];
		_textProperties = [[UIContentUnavailableTextProperties alloc] init];
		_textProperties.font = [UIFont boldSystemFontOfSize:22];
		_textProperties.color = [UIColor labelColor];
		_textProperties.lineBreakMode = NSLineBreakByTruncatingTail;
		_secondaryTextProperties = [[UIContentUnavailableTextProperties alloc] init];
		_secondaryTextProperties.font = [UIFont systemFontOfSize:15];
		_secondaryTextProperties.color = [UIColor secondaryLabelColor];
		_secondaryTextProperties.lineBreakMode = NSLineBreakByTruncatingTail;
		_buttonProperties = [[UIContentUnavailableButtonProperties alloc] init];
		_secondaryButtonProperties = [[UIContentUnavailableButtonProperties alloc] init];
		_button = [UIButtonConfiguration plainButtonConfiguration];
		_secondaryButton = [UIButtonConfiguration plainButtonConfiguration];
		_background = [UIBackgroundConfiguration clearConfiguration];
		_axesPreservingSuperviewLayoutMargins = UIAxisHorizontal;
		_directionalLayoutMargins = (NSDirectionalEdgeInsets){ 16, 32, 16, 32 };
		_imageToTextPadding = 15;
		_textToSecondaryTextPadding = 3;
		_textToButtonPadding = 20;
		_buttonToSecondaryButtonPadding = 15;
	}
	return self;
}

- (NSInteger)darlingKind { return _kind; }

+ (instancetype)emptyConfiguration { return [[self alloc] _initWithKind:DarlingUnavailableEmpty]; }

+ (instancetype)loadingConfiguration
{
	UIContentUnavailableConfiguration *configuration = [[self alloc] _initWithKind:DarlingUnavailableLoading];
	configuration.text = @"Loading...";
	configuration.textProperties.color = [UIColor secondaryLabelColor];
	configuration.textProperties.font = [UIFont systemFontOfSize:15];
	configuration.imageProperties.preferredSymbolConfiguration = [UIImageSymbolConfiguration configurationWithPointSize:32];
	configuration.imageToTextPadding = 8;
	return configuration;
}

+ (instancetype)searchConfiguration
{
	UIContentUnavailableConfiguration *configuration = [[self alloc] _initWithKind:DarlingUnavailableSearch];
	configuration.image = [UIImage systemImageNamed:@"magnifyingglass"];
	configuration.text = @"No Results";
	configuration.secondaryText = @"Check the spelling or try a new search.";
	return configuration;
}

- (id)copyWithZone:(NSZone *)zone
{
	UIContentUnavailableConfiguration *copy = [[[self class] allocWithZone:zone] _initWithKind:_kind];
	copy->_darlingValue = _darlingValue;
	copy->_image = _image;
	copy->_imageProperties = [_imageProperties copy];
	copy->_text = [_text copy];
	copy->_attributedText = [_attributedText copy];
	copy->_textProperties = [_textProperties copy];
	copy->_secondaryText = [_secondaryText copy];
	copy->_secondaryAttributedText = [_secondaryAttributedText copy];
	copy->_secondaryTextProperties = [_secondaryTextProperties copy];
	copy->_button = [_button copy];
	copy->_buttonProperties = [_buttonProperties copy];
	copy->_secondaryButton = [_secondaryButton copy];
	copy->_secondaryButtonProperties = [_secondaryButtonProperties copy];
	copy->_alignment = _alignment;
	copy->_axesPreservingSuperviewLayoutMargins = _axesPreservingSuperviewLayoutMargins;
	copy->_directionalLayoutMargins = _directionalLayoutMargins;
	copy->_imageToTextPadding = _imageToTextPadding;
	copy->_textToSecondaryTextPadding = _textToSecondaryTextPadding;
	copy->_textToButtonPadding = _textToButtonPadding;
	copy->_buttonToSecondaryButtonPadding = _buttonToSecondaryButtonPadding;
	copy->_background = [_background copy];
	return copy;
}

- (__kindof UIView<UIContentView> *)makeContentView
{
	return [[UIContentUnavailableView alloc] initWithConfiguration:self];
}

/* The search text of a state does not change the texts, on macOS either. */
- (instancetype)updatedConfigurationForState:(id)state { return [self copy]; }

+ (BOOL)supportsSecureCoding { return YES; }

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [self _initWithKind:[coder decodeIntegerForKey:@"kind"]])) {
		_text = [coder decodeObjectOfClass:[NSString class] forKey:@"text"];
		_secondaryText = [coder decodeObjectOfClass:[NSString class] forKey:@"secondaryText"];
	}
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeInteger:_kind forKey:@"kind"];
	[coder encodeObject:_text forKey:@"text"];
	[coder encodeObject:_secondaryText forKey:@"secondaryText"];
}

@end

@implementation UIContentUnavailableView {
	UIContentUnavailableConfiguration *_configuration;
	NSMutableArray<UIView *> *_column;
	NSMutableArray<NSNumber *> *_gaps;
	BOOL _scrollEnabled;
}

- (instancetype)initWithConfiguration:(UIContentUnavailableConfiguration *)configuration
{
	if ((self = [super initWithFrame:CGRectZero]))
		[self setConfiguration:configuration];
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder]))
		[self setConfiguration:[UIContentUnavailableConfiguration emptyConfiguration]];
	return self;
}

- (UIContentUnavailableConfiguration *)configuration { return [_configuration copy]; }
- (BOOL)isScrollEnabled { return _scrollEnabled; }
/* The column is not scrolled; content taller than the view is clipped. */
- (void)setScrollEnabled:(BOOL)enabled { _scrollEnabled = enabled; }

- (void)_addElement:(UIView *)view gap:(CGFloat)gap
{
	[_gaps addObject:@([_column count] > 0 ? gap : 0)];
	[_column addObject:view];
	[self addSubview:view];
}

static UILabel *textLabel(NSString *text, NSAttributedString *attributed, UIContentUnavailableTextProperties *properties,
                          NSTextAlignment alignment)
{
	UILabel *label = [[UILabel alloc] initWithFrame:CGRectZero];
	UIFont *font = properties.font;
	UIColor *color = properties.color;
	if ([attributed length] > 0) {
		NSDictionary *attributes = [attributed attributesAtIndex:0 effectiveRange:NULL];
		font = attributes[NSFontAttributeName] ?: font;
		color = attributes[NSForegroundColorAttributeName] ?: color;
		text = [attributed string];
	}
	[label setText:text];
	[label setFont:font];
	[label setTextColor:color];
	[label setTextAlignment:alignment];
	[label setLineBreakMode:properties.lineBreakMode];
	[label setNumberOfLines:properties.numberOfLines];
	return label;
}

static UIButton *actionButton(UIButtonConfiguration *configuration, UIContentUnavailableButtonProperties *properties)
{
	if ([configuration title] == nil && [configuration attributedTitle] == nil && [configuration image] == nil
	    && [[properties primaryAction] title] == nil)
		return nil;
	UIButton *button = [UIButton buttonWithConfiguration:configuration primaryAction:[properties primaryAction]];
	[button setRole:[properties role]];
	[button setEnabled:[properties isEnabled]];
	if ([properties menu] != nil) {
		[button setMenu:[properties menu]];
		[button setShowsMenuAsPrimaryAction:[properties primaryAction] == nil];
	}
	return button;
}

- (void)setConfiguration:(UIContentUnavailableConfiguration *)configuration
{
	_configuration = [configuration copy];
	for (UIView *view in _column)
		[view removeFromSuperview];
	_column = [NSMutableArray array];
	_gaps = [NSMutableArray array];
	NSTextAlignment alignment = _configuration.alignment == UIContentUnavailableAlignmentNatural
		? NSTextAlignmentNatural : NSTextAlignmentCenter;

	if (_configuration->_kind == DarlingUnavailableLoading) {
		UIActivityIndicatorView *spinner =
			[[UIActivityIndicatorView alloc] initWithActivityIndicatorStyle:UIActivityIndicatorViewStyleLarge];
		[spinner startAnimating];
		[self _addElement:spinner gap:0];
	}
	UIImage *image = _configuration.image;
	if (image != nil) {
		UIContentUnavailableImageProperties *properties = _configuration.imageProperties;
		if ([image isSymbolImage]) {
			image = [image imageWithConfiguration:properties.preferredSymbolConfiguration
				?: [UIImageSymbolConfiguration configurationWithPointSize:48]];
			if (properties.tintColor != nil)
				image = [image imageWithTintColor:properties.tintColor renderingMode:UIImageRenderingModeAlwaysOriginal];
		}
		UIImageView *view = [[UIImageView alloc] initWithImage:image];
		CGSize size = [image size], limit = properties.maximumSize;
		if (limit.width > 0 && limit.height > 0 && size.width > 0 && size.height > 0) {
			CGFloat ratio = MIN(1, MIN(limit.width / size.width, limit.height / size.height));
			[view setFrame:CGRectMake(0, 0, size.width * ratio, size.height * ratio)];
			[view setContentMode:UIViewContentModeScaleAspectFit];
		}
		[[view layer] setCornerRadius:properties.cornerRadius];
		[view setClipsToBounds:properties.cornerRadius > 0];
		[view setTintColor:properties.tintColor];
		[self _addElement:view gap:0];
	}
	if (_configuration.text != nil || _configuration.attributedText != nil)
		[self _addElement:textLabel(_configuration.text, _configuration.attributedText, _configuration.textProperties, alignment)
		              gap:_configuration.imageToTextPadding];
	if (_configuration.secondaryText != nil || _configuration.secondaryAttributedText != nil)
		[self _addElement:textLabel(_configuration.secondaryText, _configuration.secondaryAttributedText,
		                            _configuration.secondaryTextProperties, alignment)
		              gap:_configuration.textToSecondaryTextPadding];
	UIButton *first = actionButton(_configuration.button, _configuration.buttonProperties);
	if (first != nil)
		[self _addElement:first gap:_configuration.textToButtonPadding];
	UIButton *second = actionButton(_configuration.secondaryButton, _configuration.secondaryButtonProperties);
	if (second != nil)
		[self _addElement:second gap:first != nil ? _configuration.buttonToSecondaryButtonPadding
		                                          : _configuration.textToButtonPadding];
	[self setBackgroundColor:[_configuration.background backgroundColor]];
	[self invalidateIntrinsicContentSize];
	[self setNeedsLayout];
}

- (CGSize)_sizeOfElement:(UIView *)view width:(CGFloat)width
{
	CGSize size;
	if ([view isKindOfClass:[UIImageView class]] && ![view bounds].size.width)
		size = [[(UIImageView *)view image] size];
	else if ([view isKindOfClass:[UIImageView class]])
		size = [view bounds].size;
	else if ([view isKindOfClass:[UIActivityIndicatorView class]])
		size = CGSizeMake(37, 37);
	else if ([view isKindOfClass:[UILabel class]]) {
		size = [view sizeThatFits:CGSizeMake(width, CGFLOAT_MAX)];
		size.width = width;
	} else
		size = [view intrinsicContentSize];
	size.width = MIN(size.width, width);
	return size;
}

- (void)layoutSubviews
{
	[super layoutSubviews];
	NSDirectionalEdgeInsets margins = _configuration.directionalLayoutMargins;
	CGRect bounds = [self bounds];
	CGFloat width = MAX(0, bounds.size.width - margins.leading - margins.trailing);
	CGFloat height = 0;
	NSMutableArray<NSValue *> *sizes = [NSMutableArray array];
	for (NSUInteger i = 0; i < [_column count]; i++) {
		CGSize size = [self _sizeOfElement:_column[i] width:width];
		[sizes addObject:[NSValue valueWithBytes:&size objCType:@encode(CGSize)]];
		height += size.height + [_gaps[i] doubleValue];
	}
	CGFloat y = floor(MAX(margins.top, (bounds.size.height - height) / 2));
	for (NSUInteger i = 0; i < [_column count]; i++) {
		CGSize size;
		[sizes[i] getValue:&size];
		y += [_gaps[i] doubleValue];
		[_column[i] setFrame:CGRectMake(floor(margins.leading + (width - size.width) / 2), y, size.width, size.height)];
		y += size.height;
	}
}

@end
