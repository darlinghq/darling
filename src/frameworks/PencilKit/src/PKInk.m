/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <PencilKit/PKInkingTool.h>
#include "PKPlatformSupport.h"
#include <math.h>

PKInkType const PKInkTypePen = @"com.apple.ink.pen";
PKInkType const PKInkTypePencil = @"com.apple.ink.pencil";
PKInkType const PKInkTypeMarker = @"com.apple.ink.marker";
PKInkType const PKInkTypeMonoline = @"com.apple.ink.monoline";
PKInkType const PKInkTypeFountainPen = @"com.apple.ink.fountainpen";
PKInkType const PKInkTypeWatercolor = @"com.apple.ink.watercolor";
PKInkType const PKInkTypeCrayon = @"com.apple.ink.crayon";
PKInkType const PKInkTypeReed = @"com.apple.ink.reedcalligraphy";

@implementation PKInk

- (instancetype)initWithInkType:(PKInkType)type color:(_PKColor *)color
{
	if ((self = [super init])) {
		_inkType = [type copy];
		_color = [PKColorForInk(color) copy];
	}
	return self;
}

- (id)copyWithZone:(NSZone *)zone
{
	return self;
}

+ (BOOL)supportsSecureCoding
{
	return YES;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject:_inkType forKey:@"inkType"];
	CGFloat c[4] = { 0, 0, 0, 1 };
	PKGetColorComponents(_color, c);
	[coder encodeDouble:c[0] forKey:@"red"];
	[coder encodeDouble:c[1] forKey:@"green"];
	[coder encodeDouble:c[2] forKey:@"blue"];
	[coder encodeDouble:c[3] forKey:@"alpha"];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	NSString *type = [coder decodeObjectOfClass:[NSString class] forKey:@"inkType"];
	NSString *const keys[4] = { @"red", @"green", @"blue", @"alpha" };
	CGFloat c[4];
	for (int i = 0; i < 4; ++i) {
		c[i] = [coder containsValueForKey:keys[i]] ? [coder decodeDoubleForKey:keys[i]] : NAN;
		if (!isfinite(c[i]))
			return nil;
	}
	return type ? [self initWithInkType:type color:PKColorWithComponents(c)] : nil;
}

- (BOOL)isEqual:(id)other
{
	if (![other isKindOfClass:[PKInk class]] || ![_inkType isEqualToString:[other inkType]])
		return NO;
	/* By components, so that an ink equals its archived copy: a gray color comes back as an RGB one. */
	CGFloat a[4], b[4];
	if (!PKGetColorComponents(_color, a) || !PKGetColorComponents([other color], b))
		return [_color isEqual:[other color]];
	for (int i = 0; i < 4; ++i)
		if (fabs(a[i] - b[i]) > 1e-6)
			return NO;
	return YES;
}

- (NSUInteger)hash
{
	return _inkType.hash;
}

@end
