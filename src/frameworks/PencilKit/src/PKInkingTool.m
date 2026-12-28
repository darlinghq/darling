/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <PencilKit/PKInkingTool.h>

/* Only the subclasses here may use it. */
@interface PKTool ()
- (instancetype)initTool;
@end

@implementation PKTool

- (instancetype)initTool
{
	return [super init];
}

- (id)copyWithZone:(NSZone *)zone
{
	return self;
}

@end

typedef struct { CGFloat standard, minimum, maximum; } PKInkWidths;

/* As PencilKit of macOS 26.7 reports them. An ink type that is not listed gets the widths of the pen. */
static PKInkWidths widths_of_ink(PKInkType type)
{
	const struct { __unsafe_unretained PKInkType type; PKInkWidths widths; } known[] = {
		{ PKInkTypePencil, { 2.4, 2.4, 16 } },
		{ PKInkTypeMarker, { 20.625, 7.5, 60 } },
		{ PKInkTypeMonoline, { 0.5, 0.5, 4 } },
		{ PKInkTypeFountainPen, { 4, 1.5, 14 } },
		{ PKInkTypeWatercolor, { 40, 10, 80 } },
		{ PKInkTypeCrayon, { 30, 10, 50 } },
		{ PKInkTypeReed, { 29, 5, 40 } },
	};
	for (size_t i = 0; i < sizeof(known) / sizeof(known[0]); ++i)
		if ([type isEqualToString:known[i].type])
			return known[i].widths;
	return (PKInkWidths){ 2.6799, 0.8782, 25.6593 };
}

@implementation PKInkingTool

- (instancetype)initWithInk:(PKInk *)ink width:(CGFloat)width
{
	if ((self = [super initTool])) {
		_ink = ink;
		_width = width;
	}
	return self;
}

- (instancetype)initWithInkType:(PKInkType)type color:(_PKColor *)color width:(CGFloat)width
{
	return [self initWithInk:[[PKInk alloc] initWithInkType:type color:color] width:width];
}

- (instancetype)initWithInkType:(PKInkType)type color:(_PKColor *)color
{
	return [self initWithInkType:type color:color width:[PKInkingTool defaultWidthForInkType:type]];
}

+ (CGFloat)defaultWidthForInkType:(PKInkType)inkType
{
	return widths_of_ink(inkType).standard;
}

+ (CGFloat)minimumWidthForInkType:(PKInkType)inkType
{
	return widths_of_ink(inkType).minimum;
}

+ (CGFloat)maximumWidthForInkType:(PKInkType)inkType
{
	return widths_of_ink(inkType).maximum;
}

- (PKInkType)inkType
{
	return _ink.inkType;
}

- (_PKColor *)color
{
	return _ink.color;
}

@end
