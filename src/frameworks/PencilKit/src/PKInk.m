/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <PencilKit/PKInkingTool.h>

PKInkType const PKInkTypePen = @"com.apple.ink.pen";
PKInkType const PKInkTypePencil = @"com.apple.ink.pencil";
PKInkType const PKInkTypeMarker = @"com.apple.ink.marker";
PKInkType const PKInkTypeMonoline = @"com.apple.ink.monoline";
PKInkType const PKInkTypeFountainPen = @"com.apple.ink.fountainpen";
PKInkType const PKInkTypeWatercolor = @"com.apple.ink.watercolor";
PKInkType const PKInkTypeCrayon = @"com.apple.ink.crayon";
PKInkType const PKInkTypeReed = @"com.apple.ink.reedcalligraphy";

@implementation PKInk

- (instancetype)initWithInkType:(PKInkType)type color:(NSColor *)color
{
	if ((self = [super init])) {
		_inkType = [type copy];
		_color = [color copy];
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
	[coder encodeObject:_color forKey:@"color"];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	NSString *type = [coder decodeObjectOfClass:[NSString class] forKey:@"inkType"];
	NSColor *color = [coder decodeObjectOfClass:[NSColor class] forKey:@"color"];
	return type && color ? [self initWithInkType:type color:color] : nil;
}

- (BOOL)isEqual:(id)other
{
	return [other isKindOfClass:[PKInk class]] && [_inkType isEqualToString:[other inkType]] && [_color isEqual:[other color]];
}

- (NSUInteger)hash
{
	return _inkType.hash;
}

@end
