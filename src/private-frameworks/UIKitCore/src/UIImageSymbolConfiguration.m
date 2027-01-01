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
/* Symbol configurations, system symbol images and tinting.  The glyphs are
 * AppKit's replacements for Apple's symbols, reached through UIKitMacHelper. */
#import "UIKitPrivate.h"
#import "UIKitCoreAppearancePrivate.h"
#import "UIImageExtrasPrivate.h"
#import <objc/runtime.h>

static const CGFloat weightValues[] = { 0, -0.8, -0.6, -0.4, 0, 0.23, 0.3, 0.4, 0.56, 0.62 };

CGFloat UIFontWeightForImageSymbolWeight(UIImageSymbolWeight weight)
{
	return weight > UIImageSymbolWeightUnspecified && weight <= UIImageSymbolWeightBlack ? weightValues[weight] : 0;
}

/* The nearest symbol weight. */
UIImageSymbolWeight UIImageSymbolWeightForFontWeight(CGFloat weight)
{
	UIImageSymbolWeight best = UIImageSymbolWeightRegular;
	for (UIImageSymbolWeight w = UIImageSymbolWeightUltraLight; w <= UIImageSymbolWeightBlack; w++)
		if (fabs(weightValues[w] - weight) < fabs(weightValues[best] - weight))
			best = w;
	return best;
}

@interface UIImageConfiguration () {
	@public
	CGFloat _pointSize;
	UIImageSymbolWeight _weight;
	UIImageSymbolScale _symbolScale;
	UIColor *_color;
	UITraitCollection *_traits;
	NSLocale *_locale;
	UIFontTextStyle _textStyle;
	NSInteger _variableMode, _colorRenderingMode;
}
@end

@implementation UIImageConfiguration

- (id)copyWithZone:(NSZone *)zone { return self; }
- (UITraitCollection *)traitCollection { return _traits; }

/* The specified values of the other configuration win. */
- (instancetype)configurationByApplyingConfiguration:(UIImageConfiguration *)other
{
	UIImageConfiguration *result = [[[self class] alloc] init];
	result->_pointSize = other != nil && other->_pointSize > 0 ? other->_pointSize : _pointSize;
	result->_weight = other != nil && other->_weight != 0 ? other->_weight : _weight;
	result->_symbolScale = other != nil && other->_symbolScale != 0 ? other->_symbolScale : _symbolScale;
	result->_color = other != nil && other->_color != nil ? other->_color : _color;
	result->_traits = other != nil && other->_traits != nil ? other->_traits : _traits;
	result->_locale = other != nil && other->_locale != nil ? other->_locale : _locale;
	result->_textStyle = other != nil && other->_textStyle != nil ? other->_textStyle : _textStyle;
	result->_variableMode = other != nil && other->_variableMode != 0 ? other->_variableMode : _variableMode;
	result->_colorRenderingMode = other != nil && other->_colorRenderingMode != 0 ? other->_colorRenderingMode : _colorRenderingMode;
	return result;
}

- (BOOL)isEqual:(id)object
{
	if (![object isKindOfClass:[UIImageConfiguration class]])
		return NO;
	UIImageConfiguration *o = object;
	return o->_pointSize == _pointSize && o->_weight == _weight && o->_symbolScale == _symbolScale
	    && (o->_color == _color || [o->_color isEqual:_color])
	    && (o->_traits == _traits || [o->_traits isEqual:_traits])
	    && (o->_locale == _locale || [o->_locale isEqual:_locale])
	    && (o->_textStyle == _textStyle || [o->_textStyle isEqual:_textStyle])
	    && o->_variableMode == _variableMode && o->_colorRenderingMode == _colorRenderingMode;
}

- (NSUInteger)hash { return (NSUInteger)_pointSize ^ _weight << 8 ^ _symbolScale << 16; }

+ (BOOL)supportsSecureCoding { return YES; }

/* GUESS: the keys are Darling's own, so archives cannot be exchanged with
 * macOS.  A value that is not specified has no key. */
- (instancetype)initWithCoder:(NSCoder *)coder
{
	self = [super init];
	if (self != nil) {
		_pointSize = [coder decodeDoubleForKey:@"UIPointSize"];
		/* macOS keeps such a size, but here it would make the
		 * configuration unequal to itself. */
		if (!isfinite(_pointSize))
			_pointSize = 0;
		_weight = [coder decodeIntegerForKey:@"UIWeight"];
		_symbolScale = [coder decodeIntegerForKey:@"UIScale"];
		_color = [coder decodeObjectOfClass:[UIColor class] forKey:@"UIColor"];
		_traits = [coder decodeObjectOfClass:[UITraitCollection class] forKey:@"UITraitCollection"];
		_locale = [coder decodeObjectOfClass:[NSLocale class] forKey:@"UILocale"];
		_textStyle = [[coder decodeObjectOfClass:[NSString class] forKey:@"UITextStyle"] copy];
		_variableMode = [coder decodeIntegerForKey:@"UIVariableValueMode"];
		_colorRenderingMode = [coder decodeIntegerForKey:@"UIColorRenderingMode"];
	}
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	if (_pointSize != 0)
		[coder encodeDouble:_pointSize forKey:@"UIPointSize"];
	if (_weight != 0)
		[coder encodeInteger:_weight forKey:@"UIWeight"];
	if (_symbolScale != 0)
		[coder encodeInteger:_symbolScale forKey:@"UIScale"];
	if (_color != nil)
		[coder encodeObject:_color forKey:@"UIColor"];
	if (_traits != nil)
		[coder encodeObject:_traits forKey:@"UITraitCollection"];
	if (_locale != nil)
		[coder encodeObject:_locale forKey:@"UILocale"];
	if (_textStyle != nil)
		[coder encodeObject:_textStyle forKey:@"UITextStyle"];
	if (_variableMode != 0)
		[coder encodeInteger:_variableMode forKey:@"UIVariableValueMode"];
	if (_colorRenderingMode != 0)
		[coder encodeInteger:_colorRenderingMode forKey:@"UIColorRenderingMode"];
}

@end

@implementation UIImageSymbolConfiguration

static UIImageSymbolConfiguration *makeConfiguration(CGFloat pointSize, UIImageSymbolWeight weight, UIImageSymbolScale scale, UIColor *color)
{
	UIImageSymbolConfiguration *configuration = [[UIImageSymbolConfiguration alloc] init];
	configuration->_pointSize = pointSize;
	configuration->_weight = weight;
	configuration->_symbolScale = scale;
	configuration->_color = color;
	return configuration;
}

+ (instancetype)unspecifiedConfiguration { return makeConfiguration(0, 0, 0, nil); }
+ (instancetype)configurationWithScale:(UIImageSymbolScale)scale { return makeConfiguration(0, 0, scale, nil); }
+ (instancetype)configurationWithPointSize:(CGFloat)size { return makeConfiguration(size, 0, 0, nil); }
+ (instancetype)configurationWithWeight:(UIImageSymbolWeight)weight { return makeConfiguration(0, weight, 0, nil); }
+ (instancetype)configurationWithPointSize:(CGFloat)size weight:(UIImageSymbolWeight)weight { return makeConfiguration(size, weight, 0, nil); }
+ (instancetype)configurationWithPointSize:(CGFloat)size weight:(UIImageSymbolWeight)weight scale:(UIImageSymbolScale)scale
{
	return makeConfiguration(size, weight, scale, nil);
}
+ (instancetype)configurationWithFont:(UIFont *)font { return makeConfiguration([font pointSize], 0, 0, nil); }
+ (instancetype)configurationWithFont:(UIFont *)font scale:(UIImageSymbolScale)scale { return makeConfiguration([font pointSize], 0, scale, nil); }
/* The replacement glyphs have one layer, so the first color tints all of it. */
+ (instancetype)configurationWithHierarchicalColor:(UIColor *)color { return makeConfiguration(0, 0, 0, color); }
+ (instancetype)configurationWithPaletteColors:(NSArray<UIColor *> *)colors { return makeConfiguration(0, 0, 0, [colors firstObject]); }
+ (instancetype)configurationPreferringMulticolor { return makeConfiguration(0, 0, 0, nil); }
/* The replacement glyphs have one layer, so these only record the choice. */
+ (instancetype)configurationPreferringMonochrome { return makeConfiguration(0, 0, 0, nil); }
+ (instancetype)configurationWithVariableValueMode:(UIImageSymbolVariableValueMode)mode
{
	UIImageSymbolConfiguration *configuration = makeConfiguration(0, 0, 0, nil);
	configuration->_variableMode = mode;
	return configuration;
}
+ (instancetype)configurationWithColorRenderingMode:(UIImageSymbolColorRenderingMode)mode
{
	UIImageSymbolConfiguration *configuration = makeConfiguration(0, 0, 0, nil);
	configuration->_colorRenderingMode = mode;
	return configuration;
}

/* A text style's size and weight are those of its preferred font. */
+ (instancetype)configurationWithTextStyle:(UIFontTextStyle)textStyle
{
	return [self configurationWithTextStyle:textStyle scale:UIImageSymbolScaleUnspecified];
}
+ (instancetype)configurationWithTextStyle:(UIFontTextStyle)textStyle scale:(UIImageSymbolScale)scale
{
	UIImageSymbolConfiguration *configuration = makeConfiguration([[UIFont preferredFontForTextStyle:textStyle] pointSize], 0, scale, nil);
	configuration->_textStyle = [textStyle copy];
	return configuration;
}

- (UIImageSymbolConfiguration *)_copyConfiguration
{
	UIImageSymbolConfiguration *copy = makeConfiguration(_pointSize, _weight, _symbolScale, _color);
	copy->_traits = _traits;
	copy->_locale = _locale;
	copy->_textStyle = _textStyle;
	copy->_variableMode = _variableMode;
	copy->_colorRenderingMode = _colorRenderingMode;
	return copy;
}
- (instancetype)configurationWithoutTextStyle
{
	UIImageSymbolConfiguration *copy = [self _copyConfiguration];
	copy->_textStyle = nil;
	return copy;
}
- (instancetype)configurationWithoutScale
{
	UIImageSymbolConfiguration *copy = [self _copyConfiguration];
	copy->_symbolScale = 0;
	return copy;
}
- (instancetype)configurationWithoutWeight
{
	UIImageSymbolConfiguration *copy = [self _copyConfiguration];
	copy->_weight = 0;
	return copy;
}
- (instancetype)configurationWithoutPointSizeAndWeight
{
	UIImageSymbolConfiguration *copy = [self _copyConfiguration];
	copy->_weight = 0;
	copy->_pointSize = 0;
	return copy;
}
- (BOOL)isEqualToConfiguration:(UIImageSymbolConfiguration *)other { return [self isEqual:other]; }

@end

@implementation UIImageConfiguration (UIKitCoreTraitsAndLocale)

- (UIImageConfiguration *)_copyWithTraits:(UITraitCollection *)traits locale:(NSLocale *)locale
{
	UIImageConfiguration *copy = [[[self class] alloc] init];
	copy->_pointSize = _pointSize;
	copy->_weight = _weight;
	copy->_symbolScale = _symbolScale;
	copy->_color = _color;
	copy->_textStyle = _textStyle;
	copy->_variableMode = _variableMode;
	copy->_colorRenderingMode = _colorRenderingMode;
	copy->_traits = traits;
	copy->_locale = locale;
	return copy;
}

- (instancetype)configurationWithTraitCollection:(UITraitCollection *)traits { return [self _copyWithTraits:traits locale:_locale]; }
+ (instancetype)configurationWithTraitCollection:(UITraitCollection *)traits
{
	return [[[self alloc] init] _copyWithTraits:traits locale:nil];
}
- (NSLocale *)locale { return _locale; }
- (instancetype)configurationWithLocale:(NSLocale *)locale { return [self _copyWithTraits:_traits locale:locale]; }
+ (instancetype)configurationWithLocale:(NSLocale *)locale
{
	return [[[self alloc] init] _copyWithTraits:nil locale:locale];
}

@end

static const char symbolNameKey, renderingModeKey, configurationKey, preferredKey, tintKey;

/* The image's pixels replaced by color, keeping their coverage. */
static CGImageRef createTintedImage(CGImageRef source, CGColorRef color)
{
	size_t width = CGImageGetWidth(source), height = CGImageGetHeight(source);
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(NULL, width, height, 8, 0, space, (CGBitmapInfo)kCGImageAlphaPremultipliedLast);
	CGColorSpaceRelease(space);
	if (context == NULL)
		return NULL;
	CGRect rect = CGRectMake(0, 0, width, height);
	CGContextDrawImage(context, rect, source);
	CGContextSetBlendMode(context, kCGBlendModeSourceIn);
	CGContextSetFillColorWithColor(context, color);
	CGContextFillRect(context, rect);
	CGImageRef result = CGBitmapContextCreateImage(context);
	CGContextRelease(context);
	return result;
}

/* A new image object with the given pixels and the properties of original. */
static UIImage *imageFrom(UIImage *original, CGImageRef pixels)
{
	UIImage *image = _UIKitImageWithPixels(pixels, [original scale], [original imageOrientation]);
	const char *keys[] = { &symbolNameKey, &renderingModeKey, &configurationKey, &tintKey };
	for (int i = 0; i < 4; i++)
		objc_setAssociatedObject(image, keys[i], objc_getAssociatedObject(original, keys[i]), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	return image;
}

static UIImage *symbolImage(NSString *name, UIImageConfiguration *configuration, UITraitCollection *traits)
{
	if ([name length] == 0)
		return nil;
	CGFloat pointSize = configuration != nil && configuration->_pointSize > 0 ? configuration->_pointSize : 17;
	CGFloat weight = configuration != nil ? UIFontWeightForImageSymbolWeight(configuration->_weight) : 0;
	NSInteger symbolScale = configuration != nil && configuration->_symbolScale > 0 ? configuration->_symbolScale : UIImageSymbolScaleMedium;
	CGFloat pixelScale = [traits displayScale] > 0 ? [traits displayScale] : [[UIScreen mainScreen] scale];
	CGSize size = CGSizeZero;
	CGImageRef pixels = [UIMHAppearance newImageForSymbolNamed:name pointSize:pointSize weight:weight symbolScale:symbolScale
	                                                pixelScale:pixelScale pointDimensions:&size];
	if (pixels == NULL)
		return nil;
	if (configuration != nil && configuration->_color != nil) {
		CGImageRef tinted = createTintedImage(pixels, [configuration->_color CGColor]);
		if (tinted != NULL) {
			CGImageRelease(pixels);
			pixels = tinted;
		}
	}
	UIImage *image = [UIImage imageWithCGImage:pixels scale:pixelScale orientation:UIImageOrientationUp];
	CGImageRelease(pixels);
	objc_setAssociatedObject(image, &symbolNameKey, name, OBJC_ASSOCIATION_COPY_NONATOMIC);
	objc_setAssociatedObject(image, &configurationKey, configuration, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	return image;
}

@implementation UIImage (UISymbolImages)

+ (UIImage *)systemImageNamed:(NSString *)name
{
	return symbolImage(name, nil, nil);
}

/* Private; on macOS it also finds Apple's private symbols. Only those News asks for are known here, drawn as a page of
 * text. */
+ (UIImage *)_systemImageNamed:(NSString *)name
{
	NSArray *privatePages = @[ @"news", @"newsplus", @"newsplus.fill" ];
	return symbolImage([privatePages containsObject:name] ? @"doc.text" : name, nil, nil);
}

+ (UIImage *)systemImageNamed:(NSString *)name withConfiguration:(UIImageConfiguration *)configuration
{
	return symbolImage(name, configuration, nil);
}

+ (UIImage *)systemImageNamed:(NSString *)name compatibleWithTraitCollection:(UITraitCollection *)traits
{
	return symbolImage(name, nil, traits);
}

- (BOOL)isSymbolImage
{
	return objc_getAssociatedObject(self, &symbolNameKey) != nil;
}

- (UIImageRenderingMode)renderingMode
{
	return [objc_getAssociatedObject(self, &renderingModeKey) integerValue];
}

- (UIImageConfiguration *)configuration
{
	return objc_getAssociatedObject(self, &configurationKey);
}

- (UIImageSymbolConfiguration *)symbolConfiguration
{
	return (UIImageSymbolConfiguration *)[self configuration];
}

- (UIImage *)imageWithRenderingMode:(UIImageRenderingMode)mode
{
	UIImage *image = imageFrom(self, [self CGImage]);
	objc_setAssociatedObject(image, &renderingModeKey, @(mode), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	return image;
}

- (UIImage *)imageWithTintColor:(UIColor *)color renderingMode:(UIImageRenderingMode)mode
{
	CGImageRef tinted = [self CGImage] != NULL ? createTintedImage([self CGImage], [color CGColor]) : NULL;
	UIImage *image = imageFrom(self, tinted != NULL ? tinted : [self CGImage]);
	CGImageRelease(tinted);
	objc_setAssociatedObject(image, &tintKey, color, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	objc_setAssociatedObject(image, &renderingModeKey, @(mode), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	return image;
}

- (UIImage *)imageWithTintColor:(UIColor *)color
{
	/* A tinted image keeps the color when an image view shows it. */
	return [self imageWithTintColor:color renderingMode:UIImageRenderingModeAlwaysOriginal];
}

/* GUESS: private; tinted to color in original mode, a nil color gives an untinted copy (unmeasured on macOS;
 * test: tests/src/uikit_image_flat_color.m). */
- (UIImage *)_flatImageWithColor:(UIColor *)color
{
	if (color == nil)
		return imageFrom(self, [self CGImage]);
	return [self imageWithTintColor:color];
}

- (UIImage *)imageWithConfiguration:(UIImageConfiguration *)configuration
{
	UIImageConfiguration *merged = [self configuration] != nil
		? [[self configuration] configurationByApplyingConfiguration:configuration] : configuration;
	NSString *name = objc_getAssociatedObject(self, &symbolNameKey);
	UIImage *image = name != nil ? symbolImage(name, merged, nil) : nil;
	UIColor *tint = objc_getAssociatedObject(self, &tintKey);
	if (image == nil)
		image = imageFrom(self, [self CGImage]);
	else if (tint != nil)
		image = [image imageWithTintColor:tint renderingMode:[self renderingMode]];
	objc_setAssociatedObject(image, &configurationKey, merged, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	objc_setAssociatedObject(image, &renderingModeKey, objc_getAssociatedObject(self, &renderingModeKey), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	return image;
}

- (UIImage *)imageByApplyingSymbolConfiguration:(UIImageSymbolConfiguration *)configuration
{
	return [self imageWithConfiguration:configuration];
}

@end

/* What an image view shows: template images and symbols (unless asked to keep
 * their own colors) take the view's tint color. */
UIImage *_UIKitImageForDisplay(UIImage *image, UIImageView *view)
{
	if (image == nil)
		return nil;
	UIImageSymbolConfiguration *preferred = [view preferredSymbolConfiguration];
	if (preferred != nil && [image isSymbolImage])
		image = [image imageWithConfiguration:preferred];
	UIImageRenderingMode mode = [image renderingMode];
	if (mode == UIImageRenderingModeAlwaysTemplate || (mode == UIImageRenderingModeAutomatic && [image isSymbolImage])) {
		if ([image symbolConfiguration] != nil && ((UIImageConfiguration *)[image symbolConfiguration])->_color != nil)
			return image;
		return [image imageWithTintColor:[view tintColor] renderingMode:mode];
	}
	return image;
}

@implementation UIImageView (UISymbolConfiguration)

- (UIImageSymbolConfiguration *)preferredSymbolConfiguration
{
	return objc_getAssociatedObject(self, &preferredKey);
}

- (void)setPreferredSymbolConfiguration:(UIImageSymbolConfiguration *)configuration
{
	objc_setAssociatedObject(self, &preferredKey, configuration, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	[self setImage:[self image]];
}

@end

/* The registered image whose traits are all among those asked for, preferring
 * the one that names the most. */
static const char assetKey;

UIImageAsset *_UIKitImageAsset(UIImage *image) __attribute__((visibility("hidden")));
UIImageAsset *_UIKitImageAsset(UIImage *image)
{
	return objc_getAssociatedObject(image, &assetKey);
}

@implementation UIImageAsset {
	NSMutableArray<NSArray *> *_entries;    /* traits, image */
}

+ (BOOL)supportsSecureCoding { return YES; }

- (instancetype)init
{
	return [super init];
}

/* Only the images an application registers are held, and those are not
 * archived: a decoded asset is empty. */
- (instancetype)initWithCoder:(NSCoder *)coder
{
	return [self init];
}

- (void)encodeWithCoder:(NSCoder *)coder
{
}

- (UIImage *)imageWithConfiguration:(UIImageConfiguration *)configuration
{
	return [self imageWithTraitCollection:[configuration traitCollection] ?: [UITraitCollection currentTraitCollection]];
}

- (void)registerImage:(UIImage *)image withConfiguration:(UIImageConfiguration *)configuration
{
	[self registerImage:image withTraitCollection:[configuration traitCollection] ?: [UITraitCollection traitCollectionWithTraitsFromCollections:@[]]];
}

- (void)unregisterImageWithConfiguration:(UIImageConfiguration *)configuration
{
	[self unregisterImageWithTraitCollection:[configuration traitCollection] ?: [UITraitCollection traitCollectionWithTraitsFromCollections:@[]]];
}

- (void)unregisterImageWithTraitCollection:(UITraitCollection *)traits
{
	for (NSArray *entry in [_entries copy])
		if ([entry[0] isEqual:traits])
			[_entries removeObjectIdenticalTo:entry];
}

- (void)registerImage:(UIImage *)image withTraitCollection:(UITraitCollection *)traits
{
	if (_entries == nil)
		_entries = [NSMutableArray array];
	[self unregisterImageWithTraitCollection:traits];
	[_entries addObject:@[traits, image]];
	objc_setAssociatedObject(image, &assetKey, self, OBJC_ASSOCIATION_ASSIGN);
}

- (UIImage *)imageWithTraitCollection:(UITraitCollection *)traits
{
	UIImage *best = nil;
	NSInteger score = -1;
	for (NSArray *entry in _entries) {
		if (![traits containsTraitsInCollection:entry[0]])
			continue;
		UITraitCollection *wanted = entry[0];
		NSInteger named = (wanted.userInterfaceStyle != 0) + (wanted.displayScale > 0) + (wanted.horizontalSizeClass != 0)
			+ (wanted.verticalSizeClass != 0) + (wanted.userInterfaceIdiom != UIUserInterfaceIdiomUnspecified);
		if (named > score) {
			best = entry[1];
			score = named;
		}
	}
	return best;
}

@end
