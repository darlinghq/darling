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
/* Loading from bundles, resizable, animated and variant images, thumbnails
 * and the image reader.  Decoding and encoding are ImageIO's. */
#import "UIImageExtrasPrivate.h"
#import "UIKitAssetCatalog.h"
#import <UIKit/UIViewExtras.h>
#import <ImageIO/ImageIO.h>
#import <objc/runtime.h>
#import <objc/message.h>

static const char animationKey, durationKey, capsKey, modeKey, legacyKey, alignmentKey, flipsKey, baselineKey, ciKey;

/* A copy of image sharing its pixels, carrying over what has been set. */
static UIImage *derivedImage(UIImage *image, UIImageOrientation orientation)
{
	UIImage *copy = _UIKitImageWithPixels([image CGImage], [image scale], orientation);
	const char *keys[] = { &animationKey, &durationKey, &capsKey, &modeKey, &legacyKey, &alignmentKey, &flipsKey, &baselineKey, &ciKey };
	for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); i++)
		objc_setAssociatedObject(copy, keys[i], objc_getAssociatedObject(image, keys[i]), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	if ([image renderingMode] != UIImageRenderingModeAutomatic)
		copy = [copy imageWithRenderingMode:[image renderingMode]];
	return copy;
}

/*
 * The pixels of a thumbnail of source that fits the larger side of size, in points at scale.
 *
 * QUIRK: the two sides of the size do not make a box to fit in or to fill. The longer side of the pixels is the larger of
 * the two times the scale, rounded up, also when that enlarges the image; the other side follows the proportion of the
 * stored pixels, rounded down, at least 1. The alpha stays of the source's kind (straight alpha becomes premultiplied,
 * none is skipped), and gray becomes RGB. Evidence: black-box observation on macOS 26.7.3 (tier 2), UIKit for Mac.
 * Test: tests/src/uikit_image_thumbnail.m
 */
static CGImageRef thumbnailPixels(CGImageRef source, CGSize size, CGFloat scale) CF_RETURNS_RETAINED
{
	if (source == NULL || !(size.width >= 0 && size.height >= 0))
		return NULL;
	CGFloat wanted = ceil(MAX(size.width, size.height) * scale);
	// The upper bound only keeps the arithmetic and the allocation sane; it was not measured
	if (!(wanted >= 1 && wanted <= 32768))
		return NULL;

	size_t width = CGImageGetWidth(source), height = CGImageGetHeight(source);
	size_t longer = MAX(width, height), shorter = MIN(width, height);
	if (longer == 0)
		return NULL;
	size_t longSide = wanted;
	size_t shortSide = MAX((size_t)((uint64_t)shorter * longSide / longer), (size_t)1);

	CGImageAlphaInfo alpha = CGImageGetAlphaInfo(source);
	BOOL deep = CGImageGetBitsPerComponent(source) == 16;
	CGBitmapInfo info;
	switch (alpha) {
		case kCGImageAlphaNone:
		case kCGImageAlphaNoneSkipLast:
			info = (CGBitmapInfo)kCGImageAlphaNoneSkipLast;
			break;
		case kCGImageAlphaNoneSkipFirst:
			info = (CGBitmapInfo)(deep ? kCGImageAlphaNoneSkipLast : kCGImageAlphaNoneSkipFirst);
			break;
		case kCGImageAlphaPremultipliedFirst:
		case kCGImageAlphaFirst:
			info = (CGBitmapInfo)(deep ? kCGImageAlphaPremultipliedLast : kCGImageAlphaPremultipliedFirst);
			break;
		default:
			info = (CGBitmapInfo)kCGImageAlphaPremultipliedLast;
	}
	if (deep)
		info |= kCGBitmapByteOrder16Little;

	CGColorSpaceRef space = CGImageGetColorSpace(source);
	if (space != NULL && CGColorSpaceGetModel(space) == kCGColorSpaceModelRGB)
		CGColorSpaceRetain(space);
	else
		space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(NULL, width >= height ? longSide : shortSide,
			width >= height ? shortSide : longSide, deep ? 16 : 8, 0, space, info);
	CGColorSpaceRelease(space);
	if (context == NULL)
		return NULL;
	CGContextSetInterpolationQuality(context, kCGInterpolationHigh);
	CGContextDrawImage(context, CGRectMake(0, 0, CGBitmapContextGetWidth(context), CGBitmapContextGetHeight(context)), source);
	CGImageRef result = CGBitmapContextCreateImage(context);
	CGContextRelease(context);
	return result;
}

static UIImage *withAssociation(UIImage *image, const char *key, id value)
{
	UIImage *copy = derivedImage(image, [image imageOrientation]);
	objc_setAssociatedObject(copy, key, value, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	return copy;
}

/* Looks in the bundle for the name with the scale suffix that fits best. */
static UIImage *imageFileInBundle(NSString *name, NSBundle *bundle, CGFloat wanted)
{
	if ([name length] == 0)
		return nil;
	bundle = bundle ?: [NSBundle mainBundle];
	NSString *extension = [name pathExtension], *base = [name stringByDeletingPathExtension];
	if ([extension length] == 0)
		extension = @"png";
	NSInteger scale = wanted > 0 ? (NSInteger)wanted : (NSInteger)[[UIScreen mainScreen] scale];
	NSMutableArray<NSString *> *candidates = [NSMutableArray array];
	for (NSInteger s = MAX(scale, 1); s >= 1; s--)
		[candidates addObject:s > 1 ? [NSString stringWithFormat:@"%@@%ldx", base, (long)s] : base];
	for (NSString *candidate in candidates) {
		NSString *path = [bundle pathForResource:candidate ofType:extension];
		UIImage *image = path != nil ? [UIImage imageWithContentsOfFile:path] : nil;
		if (image != nil)
			return image;
	}
	return nil;
}

/* The image set of the name in the bundle's asset catalog, for the traits,
 * else an image file of the name in the bundle. */
static UIImage *imageInBundle(NSString *name, NSBundle *bundle, UITraitCollection *traits)
{
	return _UIKitCatalogImage(name, bundle, traits) ?: imageFileInBundle(name, bundle, [traits displayScale]);
}

/* The pixels of a Core Image image, through CoreImage when it is loaded. */
static CGImageRef createImageFromCIImage(id ciImage)
{
	Class contextClass = NSClassFromString(@"CIContext");
	if (ciImage == nil || contextClass == Nil)
		return NULL;
	id context = ((id (*)(Class, SEL))objc_msgSend)(contextClass, NSSelectorFromString(@"context"));
	if (context == nil || ![ciImage respondsToSelector:NSSelectorFromString(@"extent")])
		return NULL;
	CGRect extent = [[ciImage valueForKey:@"extent"] rectValue];
	return ((CGImageRef (*)(id, SEL, id, CGRect))objc_msgSend)(context, NSSelectorFromString(@"createCGImage:fromRect:"), ciImage, extent);
}

BOOL _UIKitDrawResizableImage(UIImage *image, CGContextRef context, CGRect rect)
{
	NSValue *value = objc_getAssociatedObject(image, &capsKey);
	CGImageRef pixels = [image CGImage];
	if (value == nil || pixels == NULL)
		return NO;
	UIEdgeInsets caps;
	[value getValue:&caps];
	BOOL tile = [image resizingMode] == UIImageResizingModeTile;
	CGFloat scale = [image scale];
	CGSize size = [image size];
	/* Source and destination edges, in points from the left and top. */
	CGFloat sx[4] = { 0, caps.left, size.width - caps.right, size.width };
	CGFloat sy[4] = { 0, caps.top, size.height - caps.bottom, size.height };
	CGFloat dx[4] = { 0, caps.left, rect.size.width - caps.right, rect.size.width };
	CGFloat dy[4] = { 0, caps.top, rect.size.height - caps.bottom, rect.size.height };
	CGContextSaveGState(context);
	CGContextTranslateCTM(context, rect.origin.x, rect.origin.y);
	for (int row = 0; row < 3; row++) {
		for (int column = 0; column < 3; column++) {
			CGRect from = CGRectMake(sx[column] * scale, sy[row] * scale,
			                         (sx[column + 1] - sx[column]) * scale, (sy[row + 1] - sy[row]) * scale);
			CGRect to = CGRectMake(dx[column], dy[row], dx[column + 1] - dx[column], dy[row + 1] - dy[row]);
			if (from.size.width <= 0 || from.size.height <= 0 || to.size.width <= 0 || to.size.height <= 0)
				continue;
			CGImageRef part = CGImageCreateWithImageInRect(pixels, from);
			if (part == NULL)
				continue;
			CGContextSaveGState(context);
			CGContextClipToRect(context, to);
			CGSize step = to.size;
			if (tile && column == 1)
				step.width = from.size.width / scale;
			if (tile && row == 1)
				step.height = from.size.height / scale;
			for (CGFloat y = to.origin.y; y < CGRectGetMaxY(to); y += step.height) {
				for (CGFloat x = to.origin.x; x < CGRectGetMaxX(to); x += step.width) {
					CGContextSaveGState(context);
					CGContextTranslateCTM(context, x, y + step.height);
					CGContextScaleCTM(context, 1, -1);
					CGContextDrawImage(context, CGRectMake(0, 0, step.width, step.height), part);
					CGContextRestoreGState(context);
				}
			}
			CGContextRestoreGState(context);
			CGImageRelease(part);
		}
	}
	CGContextRestoreGState(context);
	return YES;
}

CGRect _UIKitImageContentsCenter(UIImage *image)
{
	NSValue *value = objc_getAssociatedObject(image, &capsKey);
	CGSize size = [image size];
	if (value == nil || size.width <= 0 || size.height <= 0 || [image resizingMode] == UIImageResizingModeTile)
		return CGRectMake(0, 0, 1, 1);
	UIEdgeInsets caps;
	[value getValue:&caps];
	return CGRectMake(caps.left / size.width, caps.top / size.height,
	                  MAX(0, size.width - caps.left - caps.right) / size.width,
	                  MAX(0, size.height - caps.top - caps.bottom) / size.height);
}

static NSData *encoded(UIImage *image, CFStringRef type, CGFloat quality)
{
	CGImageRef pixels = [image CGImage];
	if (pixels == NULL)
		return nil;
	NSMutableData *data = [NSMutableData data];
	CGImageDestinationRef destination = CGImageDestinationCreateWithData((__bridge CFMutableDataRef)data, type, 1, NULL);
	if (destination == NULL)
		return nil;
	/* The orientation goes into the file's metadata, in EXIF numbering. */
	static const int orientations[] = { 1, 3, 8, 6, 2, 4, 5, 7 };
	NSDictionary *properties = @{ (__bridge NSString *)kCGImageDestinationLossyCompressionQuality: @(quality),
	                              (__bridge NSString *)kCGImagePropertyOrientation: @(orientations[[image imageOrientation]]) };
	CGImageDestinationAddImage(destination, pixels, (__bridge CFDictionaryRef)properties);
	bool done = CGImageDestinationFinalize(destination);
	CFRelease(destination);
	return done && [data length] > 0 ? data : nil;
}

NSData *UIImageHEICRepresentation(UIImage *image)
{
	return encoded(image, CFSTR("public.heic"), 0.8);
}

@implementation UIImage (UIKitCoreExtras)

+ (UIImage *)systemImageNamed:(NSString *)name variableValue:(double)value withConfiguration:(UIImageConfiguration *)configuration
{
	/* The replacement glyphs have no variable layers. */
	return [self systemImageNamed:name withConfiguration:configuration];
}

+ (UIImage *)imageNamed:(NSString *)name inBundle:(NSBundle *)bundle withConfiguration:(UIImageConfiguration *)configuration
{
	UIImage *image = imageInBundle(name, bundle, [configuration traitCollection]);
	return image != nil && configuration != nil
		? _UIKitImageKeepingCatalogAsset([image imageWithConfiguration:configuration], image) : image;
}

+ (UIImage *)imageNamed:(NSString *)name inBundle:(NSBundle *)bundle compatibleWithTraitCollection:(UITraitCollection *)traits
{
	return imageInBundle(name, bundle, traits);
}

+ (UIImage *)imageNamed:(NSString *)name inBundle:(NSBundle *)bundle variableValue:(double)value
      withConfiguration:(UIImageConfiguration *)configuration
{
	return [self imageNamed:name inBundle:bundle withConfiguration:configuration];
}

- (instancetype)initWithContentsOfFile:(NSString *)path
{
	UIImage *image = [UIImage imageWithContentsOfFile:path];
	if (image == nil)
		return nil;
	return [self initWithCGImage:[image CGImage] scale:[image scale] orientation:[image imageOrientation]];
}

- (instancetype)initWithData:(NSData *)data scale:(CGFloat)scale
{
	UIImage *image = [UIImage imageWithData:data scale:scale];
	if (image == nil)
		return nil;
	return [self initWithCGImage:[image CGImage] scale:[image scale] orientation:[image imageOrientation]];
}

- (instancetype)initWithData:(NSData *)data
{
	return [self initWithData:data scale:1];
}

- (instancetype)initWithCIImage:(CIImage *)ciImage scale:(CGFloat)scale orientation:(UIImageOrientation)orientation
{
	CGImageRef pixels = createImageFromCIImage(ciImage);
	if (pixels == NULL)
		return nil;
	UIImage *image = [self initWithCGImage:pixels scale:scale orientation:orientation];
	CGImageRelease(pixels);
	objc_setAssociatedObject(image, &ciKey, ciImage, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	return image;
}

- (instancetype)initWithCIImage:(CIImage *)ciImage
{
	return [self initWithCIImage:ciImage scale:1 orientation:UIImageOrientationUp];
}

+ (UIImage *)imageWithCIImage:(CIImage *)ciImage { return [[self alloc] initWithCIImage:ciImage]; }
+ (UIImage *)imageWithCIImage:(CIImage *)ciImage scale:(CGFloat)scale orientation:(UIImageOrientation)orientation
{
	return [[self alloc] initWithCIImage:ciImage scale:scale orientation:orientation];
}

- (CIImage *)CIImage { return objc_getAssociatedObject(self, &ciKey); }

+ (UIImage *)animatedImageWithImages:(NSArray<UIImage *> *)images duration:(NSTimeInterval)duration
{
	UIImage *first = [images firstObject];
	if (first == nil)
		return nil;
	UIImage *result = derivedImage(first, [first imageOrientation]);
	objc_setAssociatedObject(result, &animationKey, [images copy], OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	objc_setAssociatedObject(result, &durationKey, @(duration > 0 ? duration : [images count] / 30.0), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	return result;
}

/* Frames are named name0, name1 and so on (name1 first when there is no 0). */
+ (UIImage *)animatedImageNamed:(NSString *)name duration:(NSTimeInterval)duration
{
	NSMutableArray<UIImage *> *frames = [NSMutableArray array];
	for (int i = 0; i < 1025; i++) {
		UIImage *frame = imageInBundle([NSString stringWithFormat:@"%@%d", name, i], nil, nil);
		if (frame != nil)
			[frames addObject:frame];
		else if (i > 0)
			break;
	}
	return [self animatedImageWithImages:frames duration:duration];
}

+ (UIImage *)animatedResizableImageNamed:(NSString *)name capInsets:(UIEdgeInsets)caps
                            resizingMode:(UIImageResizingMode)mode duration:(NSTimeInterval)duration
{
	return [[self animatedImageNamed:name duration:duration] resizableImageWithCapInsets:caps resizingMode:mode];
}

+ (UIImage *)animatedResizableImageNamed:(NSString *)name capInsets:(UIEdgeInsets)caps duration:(NSTimeInterval)duration
{
	return [self animatedResizableImageNamed:name capInsets:caps resizingMode:UIImageResizingModeTile duration:duration];
}

- (NSArray<UIImage *> *)images { return objc_getAssociatedObject(self, &animationKey); }
- (NSTimeInterval)duration { return [objc_getAssociatedObject(self, &durationKey) doubleValue]; }

- (void)drawInRect:(CGRect)rect blendMode:(CGBlendMode)blendMode alpha:(CGFloat)alpha
{
	CGContextRef context = UIGraphicsGetCurrentContext();
	if (context == NULL)
		return;
	CGContextSaveGState(context);
	CGContextSetBlendMode(context, blendMode);
	CGContextSetAlpha(context, alpha);
	[self drawInRect:rect];
	CGContextRestoreGState(context);
}

- (void)drawAtPoint:(CGPoint)point blendMode:(CGBlendMode)blendMode alpha:(CGFloat)alpha
{
	[self drawInRect:CGRectMake(point.x, point.y, [self size].width, [self size].height) blendMode:blendMode alpha:alpha];
}

- (void)drawAsPatternInRect:(CGRect)rect
{
	CGContextRef context = UIGraphicsGetCurrentContext();
	CGSize size = [self size];
	if (context == NULL || size.width <= 0 || size.height <= 0)
		return;
	CGContextSaveGState(context);
	CGContextClipToRect(context, rect);
	for (CGFloat y = rect.origin.y; y < CGRectGetMaxY(rect); y += size.height)
		for (CGFloat x = rect.origin.x; x < CGRectGetMaxX(rect); x += size.width)
			[self drawAtPoint:CGPointMake(x, y)];
	CGContextRestoreGState(context);
}

- (UIImage *)resizableImageWithCapInsets:(UIEdgeInsets)caps resizingMode:(UIImageResizingMode)mode
{
	UIImage *result = withAssociation(self, &capsKey, [NSValue valueWithBytes:&caps objCType:@encode(UIEdgeInsets)]);
	objc_setAssociatedObject(result, &modeKey, @(mode), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	return result;
}

- (UIImage *)resizableImageWithCapInsets:(UIEdgeInsets)caps
{
	return [self resizableImageWithCapInsets:caps resizingMode:UIImageResizingModeTile];
}

/* The one-point column and row after the caps stretch. */
- (UIImage *)stretchableImageWithLeftCapWidth:(NSInteger)left topCapHeight:(NSInteger)top
{
	CGSize size = [self size];
	UIEdgeInsets caps = UIEdgeInsetsMake(top, left, top > 0 ? MAX(0, size.height - top - 1) : 0,
	                                     left > 0 ? MAX(0, size.width - left - 1) : 0);
	UIImage *result = [self resizableImageWithCapInsets:caps resizingMode:UIImageResizingModeStretch];
	objc_setAssociatedObject(result, &legacyKey, @[@(left), @(top)], OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	return result;
}

- (NSInteger)leftCapWidth { return [[objc_getAssociatedObject(self, &legacyKey) firstObject] integerValue]; }
- (NSInteger)topCapHeight { return [[objc_getAssociatedObject(self, &legacyKey) lastObject] integerValue]; }

- (UIEdgeInsets)capInsets
{
	UIEdgeInsets caps = UIEdgeInsetsZero;
	[(NSValue *)objc_getAssociatedObject(self, &capsKey) getValue:&caps];
	return caps;
}

- (UIImageResizingMode)resizingMode { return [objc_getAssociatedObject(self, &modeKey) integerValue]; }

- (UIImage *)imageWithAlignmentRectInsets:(UIEdgeInsets)insets
{
	return withAssociation(self, &alignmentKey, [NSValue valueWithBytes:&insets objCType:@encode(UIEdgeInsets)]);
}

- (UIEdgeInsets)alignmentRectInsets
{
	UIEdgeInsets insets = UIEdgeInsetsZero;
	[(NSValue *)objc_getAssociatedObject(self, &alignmentKey) getValue:&insets];
	return insets;
}

- (UIImage *)imageFlippedForRightToLeftLayoutDirection { return withAssociation(self, &flipsKey, @YES); }
- (BOOL)flipsForRightToLeftLayoutDirection { return [objc_getAssociatedObject(self, &flipsKey) boolValue]; }

- (UIImage *)imageWithHorizontallyFlippedOrientation
{
	static const UIImageOrientation mirrored[] = {
		UIImageOrientationUpMirrored, UIImageOrientationDownMirrored, UIImageOrientationLeftMirrored,
		UIImageOrientationRightMirrored, UIImageOrientationUp, UIImageOrientationDown,
		UIImageOrientationLeft, UIImageOrientationRight,
	};
	return derivedImage(self, mirrored[[self imageOrientation]]);
}

- (UIImage *)imageWithBaselineOffsetFromBottom:(CGFloat)offset { return withAssociation(self, &baselineKey, @(offset)); }
- (UIImage *)imageWithoutBaseline { return withAssociation(self, &baselineKey, nil); }
- (CGFloat)baselineOffsetFromBottom { return [objc_getAssociatedObject(self, &baselineKey) doubleValue]; }
- (BOOL)hasBaseline { return objc_getAssociatedObject(self, &baselineKey) != nil; }

/* Images are decoded when they are created. */
- (UIImage *)imageByPreparingForDisplay { return self; }

- (void)prepareForDisplayWithCompletionHandler:(void (^)(UIImage *))completion
{
	dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{ completion(self); });
}

- (UIImage *)imageByPreparingThumbnailOfSize:(CGSize)size
{
	CGImageRef pixels = thumbnailPixels([self CGImage], size, [self scale]);
	if (pixels == NULL)
		return nil;
	UIImage *thumbnail = _UIKitImageWithPixels(pixels, [self scale], [self imageOrientation]);
	CGImageRelease(pixels);
	if ([self renderingMode] != UIImageRenderingModeAutomatic)
		thumbnail = [thumbnail imageWithRenderingMode:[self renderingMode]];
	return thumbnail;
}

- (void)prepareThumbnailOfSize:(CGSize)size completionHandler:(void (^)(UIImage *))completion
{
	dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
		completion([self imageByPreparingThumbnailOfSize:size]);
	});
}

- (UIImage *)imageRestrictedToStandardDynamicRange { return self; }
- (BOOL)isHighDynamicRange { return NO; }

- (UIGraphicsImageRendererFormat *)imageRendererFormat
{
	UIGraphicsImageRendererFormat *format = [[UIGraphicsImageRendererFormat alloc] init];
	[format setScale:[self scale]];
	return format;
}

- (UITraitCollection *)traitCollection
{
	UITraitCollection *traits = [[self configuration] traitCollection];
	return [UITraitCollection traitCollectionWithTraitsFromCollections:
	        @[traits ?: [UITraitCollection traitCollectionWithTraitsFromCollections:@[]],
	          [UITraitCollection traitCollectionWithDisplayScale:[self scale]]]];
}

- (UIImageAsset *)imageAsset { return _UIKitImageAsset(self) ?: _UIKitCatalogImageAssetOf(self); }

+ (UIImage *)actionsImage { return [self systemImageNamed:@"ellipsis.circle"]; }
+ (UIImage *)addImage { return [self systemImageNamed:@"plus"]; }
+ (UIImage *)removeImage { return [self systemImageNamed:@"minus"]; }
+ (UIImage *)checkmarkImage { return [self systemImageNamed:@"checkmark"]; }
+ (UIImage *)strokedCheckmarkImage { return [self systemImageNamed:@"checkmark.circle"]; }

@end

