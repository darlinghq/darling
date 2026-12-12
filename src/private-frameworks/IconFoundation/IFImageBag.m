// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

#import "IconFoundationInternal.h"

@interface IFImageBag : NSObject {
	NSMutableArray<IFImage *> *_images;
}
- (instancetype)initWithImages:(NSArray<IFImage *> *)images;
- (void)insertImage:(IFImage *)image;
@end

@implementation IFImageBag
- (instancetype)init
{
	return [self initWithImages:nil];
}

- (instancetype)initWithImages:(NSArray<IFImage *> *)images
{
	self = [super init];
	if (self) {
		_images = [NSMutableArray array];
		for (IFImage *image in images) {
			[self insertImage:image];
		}
	}
	return self;
}

- (void)insertImage:(IFImage *)image
{
	if (![image isKindOfClass:[IFImage class]] || !image.data) {
		return;
	}
	@synchronized (self) {
		NSUInteger existing = [_images indexOfObjectPassingTest:^BOOL(IFImage *other, NSUInteger index, BOOL *stop) {
			(void)index;
			(void)stop;
			return other.darlingImageScale == image.darlingImageScale && CGSizeEqualToSize(other.pixelSize, image.pixelSize);
		}];
		if (existing == NSNotFound) {
			[_images addObject:image];
		} else {
			_images[existing] = image;
		}
	}
}

- (NSArray<IFImage *> *)images
{
	@synchronized (self) {
		return [_images copy];
	}
}

- (NSDictionary<NSNumber *, NSArray<IFImage *> *> *)imagesByScale
{
	NSMutableDictionary<NSNumber *, NSMutableArray<IFImage *> *> *groups = [NSMutableDictionary dictionary];
	for (IFImage *image in self.images) {
		NSNumber *key = @(image.darlingImageScale);
		if (!groups[key]) {
			groups[key] = [NSMutableArray array];
		}
		[groups[key] addObject:image];
	}
	return groups;
}

- (NSArray<IFImage *> *)imagesForScale:(CGFloat)scale
{
	NSDictionary *groups = self.imagesByScale;
	NSArray<IFImage *> *matching = groups[@(scale)];
	NSNumber *fallback = [[groups.allKeys sortedArrayUsingSelector:@selector(compare:)] lastObject];
	return matching ?: (fallback ? groups[fallback] : @[]);
}

- (IFImage *)imageForSize:(CGSize)size scale:(CGFloat)scale
{
	IFImage *best = nil;
	IFImage *largest = nil;
	for (IFImage *image in [self imagesForScale:scale]) {
		CGSize pixels = image.pixelSize;
		CGFloat ratio = image.darlingImageScale;
		if (!largest || image.dimension > largest.dimension) {
			largest = image;
		}
		if (pixels.width >= size.width * ratio && pixels.height >= size.height * ratio &&
		    (!best || image.dimension < best.dimension)) {
			best = image;
		}
	}
	return best ?: largest;
}
@end
