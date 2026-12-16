// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

#import "IconFoundationInternal.h"

@interface IFImageSpecification : NSObject {
	CGSize _size;
	CGFloat _scale;
	CGFloat _relativeInset;
	CGSize _minimumSize;
	NSSet<NSString *> *_tags;
}
@property(nonatomic, readonly) CGSize size;
@property(nonatomic, readonly) CGSize pixelSize;
@property(nonatomic, readonly) CGFloat scale;
@property(nonatomic, readonly) CGFloat relativeInset;
@property(nonatomic, readonly) CGSize minimumSize;
@property(nonatomic, readonly) NSSet<NSString *> *tags;
- (instancetype)initWithSize:(CGFloat)side minimum:(CGFloat)minimum scale:(CGFloat)scale
	relativeInset:(CGFloat)inset tags:(NSSet<NSString *> *)tags;
@end

@implementation IFImageSpecification
@synthesize size = _size, scale = _scale, relativeInset = _relativeInset;
@synthesize minimumSize = _minimumSize, tags = _tags;

- (instancetype)initWithSize:(CGFloat)side minimum:(CGFloat)minimum scale:(CGFloat)scale
	relativeInset:(CGFloat)inset tags:(NSSet<NSString *> *)tags
{
	self = [super init];
	if (self) {
		_size = CGSizeMake(side, side);
		_minimumSize = CGSizeMake(minimum, minimum);
		_tags = [tags copy];
		_scale = scale;
		_relativeInset = inset;
	}
	return self;
}

- (CGSize)pixelSize { return CGSizeMake(_size.width * _scale, _size.height * _scale); }
- (CGSize)pixelsSize { return self.pixelSize; }
- (CGFloat)dimension { return MAX(_size.width, _size.height); }
@end

@interface IFIconSpecification : NSObject {
	NSArray<IFImageSpecification *> *_specifications;
	NSArray<NSArray<IFImageSpecification *> *> *_variants;
	CGSize _minSize;
	CGSize _maxSize;
	CGFloat _maxScale;
}
- (instancetype)initWithSpecifications:(NSArray<IFImageSpecification *> *)specifications
	variantSizes:(NSArray<NSNumber *> *)variantSizes maximumSize:(CGFloat)maximum;
@end

enum IconTags {
	Optional = 1 << 0, HomeScreen = 1 << 1, Recommended = 1 << 2,
	Required = 1 << 3, AppStore = 1 << 4,
};

static NSSet<NSString *> *tagsForFlags(unsigned mask)
{
	NSArray<NSString *> *names = @[@"IFImageSpecificationTagOptional", @"IFImageSpecificationTagHomeScreen",
		@"IFImageSpecificationTagRecomended", @"IFImageSpecificationTagRequired", @"IFImageSpecificationTagAppStore"];
	NSMutableSet *tags = [NSMutableSet set];
	for (NSUInteger i = 0; i < names.count; ++i) {
		if (mask & (1U << i)) {
			[tags addObject:names[i]];
		}
	}
	return tags;
}

@implementation IFIconSpecification
+ (instancetype)macosIconSpecification
{
	NSMutableArray *specifications = [NSMutableArray array];
	for (NSUInteger scale = 1; scale <= 2; ++scale) {
		CGFloat minimum = 0;
		for (NSNumber *size in @[@16, @18, @24, @32, @128, @256, @512]) {
			[specifications addObject:[[IFImageSpecification alloc] initWithSize:size.doubleValue minimum:minimum
				scale:scale relativeInset:100.0 / 1024.0 tags:nil]];
			minimum = size.doubleValue + 1;
		}
	}
	return [[self alloc] initWithSpecifications:specifications variantSizes:@[@16, @18, @24, @32] maximumSize:512];
}

+ (instancetype)defaultIconSpecification
{
	return [self macosIconSpecification];
}

+ (instancetype)iosAppIconSpecification
{
	// Sizes, lower bounds, scales, and tags observed from the current iOS app icon specification.
	static const struct { double side, minimum; unsigned scale, tags; } entries[] = {
		{20,0,1,Optional}, {29,21,1,Optional}, {40,30,1,Optional}, {56,41,1,0},
		{60,57,1,HomeScreen|Optional}, {64,61,1,HomeScreen|Recommended}, {68,65,1,HomeScreen|Recommended},
		{72,69,1,0}, {72,73,1,0}, {72,73,1,0}, {76,73,1,HomeScreen|Optional}, {80,77,1,0},
		{1024,81,1,Required|AppStore},
		{20,0,2,Recommended}, {29,21,2,Optional}, {38,30,2,Optional}, {40,39,2,Recommended}, {56,41,2,0},
		{60,57,2,HomeScreen|Recommended}, {64,61,2,HomeScreen|Recommended}, {68,65,2,HomeScreen},
		{76,69,2,HomeScreen|Recommended}, {80,77,2,0}, {83.5,81,2,HomeScreen|Recommended}, {176,84,2,Optional},
		{20,0,3,Recommended}, {29,21,3,Optional}, {38,30,3,Optional}, {40,39,3,Recommended}, {56,41,3,0},
		{60,57,3,HomeScreen|Recommended}, {64,61,3,HomeScreen|Recommended}, {68,65,3,HomeScreen},
		{76,69,3,0}, {80,77,3,0}, {176,81,3,Optional},
	};
	NSMutableArray *specifications = [NSMutableArray array];
	for (NSUInteger i = 0; i < sizeof(entries) / sizeof(entries[0]); ++i) {
		[specifications addObject:[[IFImageSpecification alloc] initWithSize:entries[i].side minimum:entries[i].minimum
			scale:entries[i].scale relativeInset:0 tags:tagsForFlags(entries[i].tags)]];
	}
	return [[self alloc] initWithSpecifications:specifications variantSizes:@[@60] maximumSize:176];
}

- (instancetype)initWithSpecifications:(NSArray<IFImageSpecification *> *)specifications
	variantSizes:(NSArray<NSNumber *> *)variantSizes maximumSize:(CGFloat)maximum
{
	self = [super init];
	if (self) {
		NSMutableArray *variants = [NSMutableArray array];
		for (IFImageSpecification *entry in specifications) {
			if ([variantSizes containsObject:@(entry.size.width)]) {
				[variants addObject:entry];
			}
		}
		_specifications = [specifications copy];
		_variants = @[[variants copy]];
		_minSize = _specifications.firstObject.size;
		_maxSize = CGSizeMake(maximum, maximum);
		_maxScale = _specifications.lastObject.scale;
	}
	return self;
}

- (NSString *)name { return @"Application Icon"; }
- (NSArray<IFImageSpecification *> *)imageSpecifications { return _specifications; }
- (NSArray<IFImageSpecification *> *)allImageSpecifications { return _specifications; }
- (NSArray *)variants { return _variants; }
- (NSArray *)allVariants { return _variants; }
- (CGSize)minSize { return _minSize; }
- (CGSize)maxSize { return _maxSize; }
- (CGFloat)minScale { return 1; }
- (CGFloat)maxScale { return _maxScale; }

- (IFImageSpecification *)imageSpecificationForSize:(CGSize)size scale:(CGFloat)scale
{
	CGFloat selectedScale = (scale == 1 || scale == 2 || scale == 3) && scale <= _maxScale ? scale : _maxScale;
	IFImageSpecification *largest = nil;
	for (IFImageSpecification *entry in _specifications) {
		if (entry.scale == selectedScale) {
			largest = entry;
			if (entry.size.width >= size.width && entry.size.height >= size.height) {
				return entry;
			}
		}
	}
	return largest;
}
@end
