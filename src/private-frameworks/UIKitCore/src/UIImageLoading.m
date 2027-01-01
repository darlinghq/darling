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
#import "UIImageExtrasPrivate.h"
#import "UIKitAssetCatalog.h"
#import <ImageIO/ImageIO.h>

/* Loading and drawing images.  Decoding is ImageIO's; drawing is
 * CoreGraphics' into the current UIKit context. */
@implementation UIImage (UIKitCoreLoading)

/* A file name's "@2x"/"@3x" suffix gives the scale. */
static CGFloat scaleFromName(NSString *path)
{
	NSString *base = [[path lastPathComponent] stringByDeletingPathExtension];
	if ([base hasSuffix:@"@3x"])
		return 3;
	if ([base hasSuffix:@"@2x"])
		return 2;
	return 1;
}

+ (UIImage *)imageWithData:(NSData *)data scale:(CGFloat)scale
{
	if ([data length] == 0)
		return nil;
	CGImageSourceRef source = CGImageSourceCreateWithData((__bridge CFDataRef)data, NULL);
	if (source == NULL)
		return nil;
	CGImageRef image = CGImageSourceGetCount(source) > 0 ? CGImageSourceCreateImageAtIndex(source, 0, NULL) : NULL;
	CFRelease(source);
	if (image == NULL)
		return nil;
	UIImage *result = [UIImage imageWithCGImage:image scale:scale > 0 ? scale : 1 orientation:UIImageOrientationUp];
	CGImageRelease(image);
	return result;
}

+ (UIImage *)imageWithData:(NSData *)data
{
	return [self imageWithData:data scale:1];
}

+ (UIImage *)imageWithContentsOfFile:(NSString *)path
{
	if (path == nil)
		return nil;
	return [self imageWithData:[NSData dataWithContentsOfFile:path] scale:scaleFromName(path)];
}

/* Looks in the main bundle's asset catalog for an image set of the name, for
 * the current traits, then in the main bundle for the name as given, then
 * with the screen's scale suffix and the png extension. */
+ (UIImage *)imageNamed:(NSString *)name
{
	if ([name length] == 0)
		return nil;
	UIImage *fromCatalog = _UIKitCatalogImage(name, nil, nil);
	if (fromCatalog != nil)
		return fromCatalog;
	static NSCache *cache;
	static dispatch_once_t once;
	dispatch_once(&once, ^{ cache = [[NSCache alloc] init]; });
	UIImage *cached = [cache objectForKey:name];
	if (cached != nil)
		return cached;
	NSBundle *bundle = [NSBundle mainBundle];
	NSString *extension = [name pathExtension];
	NSString *base = [name stringByDeletingPathExtension];
	if ([extension length] == 0)
		extension = @"png";
	NSInteger screenScale = (NSInteger)[[UIScreen mainScreen] scale];
	NSMutableArray<NSString *> *candidates = [NSMutableArray array];
	for (NSInteger s = MAX(screenScale, 1); s >= 1; s--)
		[candidates addObject:s > 1 ? [NSString stringWithFormat:@"%@@%ldx", base, (long)s] : base];
	for (NSString *candidate in candidates) {
		NSString *path = [bundle pathForResource:candidate ofType:extension];
		UIImage *image = path != nil ? [self imageWithContentsOfFile:path] : nil;
		if (image != nil) {
			[cache setObject:image forKey:name];
			return image;
		}
	}
	return nil;
}

- (void)drawInRect:(CGRect)rect
{
	CGContextRef context = UIGraphicsGetCurrentContext();
	CGImageRef image = [self CGImage];
	if (context == NULL || image == NULL)
		return;
	if (_UIKitDrawResizableImage(self, context, rect))
		return;
	/* The UIKit context is flipped; CGContextDrawImage draws upwards. */
	CGContextSaveGState(context);
	CGContextTranslateCTM(context, rect.origin.x, rect.origin.y + rect.size.height);
	CGContextScaleCTM(context, 1, -1);
	CGContextDrawImage(context, CGRectMake(0, 0, rect.size.width, rect.size.height), image);
	CGContextRestoreGState(context);
}

- (void)drawAtPoint:(CGPoint)point
{
	CGSize size = [self size];
	[self drawInRect:CGRectMake(point.x, point.y, size.width, size.height)];
}

@end

UIImage *_UIKitImageForDisplay(UIImage *image, UIImageView *view);

@interface UIImageView (DarlingSymbolEffects)
/* In SymbolEffects.swift, so only when UIKit is built with Swift. */
- (void)_darlingEndSymbolEffects;
@end

@implementation UIImageView {
	UIImage *_image;
	UIImage *_highlightedImage;
	BOOL _highlighted;
}

- (instancetype)initWithImage:(UIImage *)image
{
	CGSize size = image != nil ? [image size] : CGSizeZero;
	if ((self = [super initWithFrame:CGRectMake(0, 0, size.width, size.height)])) {
		[self setUserInteractionEnabled:NO];
		[self setImage:image];
	}
	return self;
}

- (instancetype)initWithFrame:(CGRect)frame
{
	if ((self = [super initWithFrame:frame]))
		[self setUserInteractionEnabled:NO];
	return self;
}

- (void)_showImage
{
	UIImage *shown = _highlighted && _highlightedImage != nil ? _highlightedImage : _image;
	/* An image with an asset shows the asset's image for the view's traits. */
	UIImage *forTraits = [[shown imageAsset] imageWithTraitCollection:[self traitCollection]];
	if (forTraits != nil)
		shown = _UIKitImageKeepingCatalogAsset(forTraits, shown);
	shown = _UIKitImageForDisplay(shown, self);
	[[self layer] setContents:(__bridge id)[shown CGImage]];
	[[self layer] setContentsScale:shown != nil ? [shown scale] : 1];
	[[self layer] setContentsCenter:shown != nil ? _UIKitImageContentsCenter(shown) : CGRectMake(0, 0, 1, 1)];
}

- (void)tintColorDidChange { [super tintColorDidChange]; [self _showImage]; }
- (void)traitCollectionDidChange:(UITraitCollection *)previous { [super traitCollectionDidChange:previous]; [self _showImage]; }
- (UIImage *)image { return _image; }
- (void)setImage:(UIImage *)image
{
	_image = image;
	if (![image isSymbolImage] && [self respondsToSelector:@selector(_darlingEndSymbolEffects)])
		[self _darlingEndSymbolEffects];
	[self _showImage];
	[self invalidateIntrinsicContentSize];
}
- (UIImage *)highlightedImage { return _highlightedImage; }
- (void)setHighlightedImage:(UIImage *)image { _highlightedImage = image; [self _showImage]; }
- (BOOL)isHighlighted { return _highlighted; }
- (void)setHighlighted:(BOOL)highlighted { _highlighted = highlighted; [self _showImage]; }

- (CGSize)intrinsicContentSize
{
	return _image != nil ? [_image size] : CGSizeMake(-1, -1);
}

- (CGSize)sizeThatFits:(CGSize)size
{
	return _image != nil ? [_image size] : CGSizeZero;
}

@end
