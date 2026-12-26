/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <PencilKit/PKDrawing.h>
#include <math.h>

NSString * const PKAppleDrawingTypeIdentifier = @"com.apple.drawing";

/*
 * The saved form is Darling's own: a binary property list. The format of macOS is not documented, so drawings cannot be
 * exchanged with it. The first key tells the two apart.
 */
static NSString * const kFormat = @"DarlingDrawingVersion";
static const NSInteger kVersion = 1;
/* x, y, time, width, height, opacity, force, azimuth, altitude */
enum { POINT_VALUES = 9 };
/* Larger numbers in the data of a drawing are taken as damage, so they are limited when it is saved. */
static const double kLargest = 1e12;
/*
 * Limits of masks. AppKit takes time that grows with the square of the number of elements to read a path, and with the size
 * of a curve to find out whether a point is inside.
 */
static const double kLargestMaskPlace = 1e6;
enum { MAX_MASK_ELEMENTS = 16384 };

static NSNumber *limited(double value, double largest)
{
	return @(isnan(value) ? 0 : fmin(fmax(value, -largest), largest));
}

static NSNumber *number(double value)
{
	return limited(value, kLargest);
}

static NSArray *numbers_from_transform(CGAffineTransform t)
{
	return @[ number(t.a), number(t.b), number(t.c), number(t.d), number(t.tx), number(t.ty) ];
}

/* Red, green, blue and opacity in sRGB. A color without such components, for example a pattern, is saved as black. */
static NSArray *numbers_from_color(NSColor *color)
{
	NSColor *rgb = [color colorUsingColorSpace:[NSColorSpace sRGBColorSpace]];
	if (!rgb)
		return @[ @0, @0, @0, @1 ];
	return @[ number(rgb.redComponent), number(rgb.greenComponent), number(rgb.blueComponent), number(rgb.alphaComponent) ];
}

/* The number of points that an element of a path has, or -1 for an unknown element. */
static int points_of_element(NSInteger element)
{
	switch (element) {
	case NSMoveToBezierPathElement:
	case NSLineToBezierPathElement:
		return 1;
	case NSCurveToBezierPathElement:
		return 3;
	case NSClosePathBezierPathElement:
		return 0;
	default:
		return -1;
	}
}

/*
 * The winding rule, then each element followed by its points. Elements before the first move draw nothing and are left out.
 * A mask with too many elements is saved as its box.
 */
static NSArray *numbers_from_mask(NSBezierPath *path)
{
	if (path.elementCount > MAX_MASK_ELEMENTS)
		path = [NSBezierPath bezierPathWithRect:path.bounds];
	BOOL moved = NO;
	NSMutableArray *numbers = [NSMutableArray arrayWithObject:@(path.windingRule)];
	for (NSInteger i = 0; i < path.elementCount; ++i) {
		NSPoint points[3];
		NSInteger element = [path elementAtIndex:i associatedPoints:points];
		moved = moved || element == NSMoveToBezierPathElement;
		if (!moved)
			continue;
		[numbers addObject:@(element)];
		for (int k = 0; k < points_of_element(element); ++k)
			[numbers addObjectsFromArray:@[ limited(points[k].x, kLargestMaskPlace), limited(points[k].y, kLargestMaskPlace) ]];
	}
	return numbers;
}

/*
 * Whether object is an array of usable numbers. Its count is taken from budget, which starts as the size of the data: an
 * array has at least a byte for each of its values there, so more values than that mean that a small file names the same
 * array very often.
 */
static BOOL is_number_array(id object, NSUInteger *budget)
{
	if (![object isKindOfClass:[NSArray class]] || [object count] > *budget)
		return NO;
	*budget -= [object count];
	for (id number in object)
		if (![number isKindOfClass:[NSNumber class]] || !(fabs([number doubleValue]) <= kLargest))
			return NO;
	return YES;
}

/* nil if the numbers do not describe a mask as numbers_from_mask makes it */
static NSBezierPath *mask_from_numbers(NSArray *numbers)
{
	NSUInteger count = numbers.count;
	if (count == 0)
		return nil;
	NSBezierPath *path = [NSBezierPath bezierPath];
	path.windingRule = [numbers[0] integerValue] == NSEvenOddWindingRule ? NSEvenOddWindingRule : NSNonZeroWindingRule;
	for (NSUInteger i = 1; i < count;) {
		NSInteger element = [numbers[i++] integerValue];
		int needed = points_of_element(element);
		/* Every path starts with a move. */
		if (needed < 0 || count - i < 2 * (NSUInteger)needed || path.elementCount == MAX_MASK_ELEMENTS ||
		    (path.elementCount == 0 && element != NSMoveToBezierPathElement))
			return nil;
		NSPoint points[3];
		for (int k = 0; k < needed; ++k, i += 2) {
			points[k] = NSMakePoint([numbers[i] doubleValue], [numbers[i + 1] doubleValue]);
			if (fabs(points[k].x) > kLargestMaskPlace || fabs(points[k].y) > kLargestMaskPlace)
				return nil;
		}
		if (element == NSMoveToBezierPathElement)
			[path moveToPoint:points[0]];
		else if (element == NSLineToBezierPathElement)
			[path lineToPoint:points[0]];
		else if (element == NSCurveToBezierPathElement)
			[path curveToPoint:points[2] controlPoint1:points[0] controlPoint2:points[1]];
		else
			[path closePath];
	}
	return path;
}

static NSDictionary *plist_from_stroke(PKStroke *stroke)
{
	NSMutableArray *values = [NSMutableArray arrayWithCapacity:stroke.path.count * POINT_VALUES];
	for (NSUInteger i = 0; i < stroke.path.count; ++i) {
		PKStrokePoint *p = stroke.path[i];
		[values addObjectsFromArray:@[ number(p.location.x), number(p.location.y), number(p.timeOffset), number(p.size.width), number(p.size.height),
					       number(p.opacity), number(p.force), number(p.azimuth), number(p.altitude) ]];
	}
	NSMutableDictionary *plist = [@{
		@"ink": stroke.ink.inkType,
		@"color": numbers_from_color(stroke.ink.color),
		@"points": values,
		@"date": stroke.path.creationDate,
		@"transform": numbers_from_transform(stroke.transform),
	} mutableCopy];
	if (stroke.mask)
		plist[@"mask"] = numbers_from_mask(stroke.mask);
	return plist;
}

/* nil if the property list does not describe a stroke */
static PKStroke *stroke_from_plist(id plist, NSUInteger *budget)
{
	if (![plist isKindOfClass:[NSDictionary class]])
		return nil;
	NSString *type = plist[@"ink"];
	NSArray *values = plist[@"points"], *t = plist[@"transform"], *c = plist[@"color"], *outline = plist[@"mask"];
	NSDate *date = plist[@"date"];
	if (![type isKindOfClass:[NSString class]] || ![date isKindOfClass:[NSDate class]] ||
	    !is_number_array(values, budget) || values.count % POINT_VALUES != 0 ||
	    !is_number_array(t, budget) || t.count != 6 || !is_number_array(c, budget) || c.count != 4)
		return nil;
	NSBezierPath *mask = nil;
	if (outline && (!is_number_array(outline, budget) || !(mask = mask_from_numbers(outline))))
		return nil;

	NSMutableArray<PKStrokePoint *> *points = [NSMutableArray arrayWithCapacity:values.count / POINT_VALUES];
	for (NSUInteger i = 0; i < values.count; i += POINT_VALUES) {
		double v[POINT_VALUES];
		for (NSUInteger k = 0; k < POINT_VALUES; ++k)
			v[k] = [values[i + k] doubleValue];
		[points addObject:[[PKStrokePoint alloc] initWithLocation:CGPointMake(v[0], v[1]) timeOffset:v[2] size:CGSizeMake(v[3], v[4])
								  opacity:v[5] force:v[6] azimuth:v[7] altitude:v[8]]];
	}
	CGFloat rgba[4];
	for (int k = 0; k < 4; ++k)
		rgba[k] = [c[k] doubleValue];
	NSColor *color = [NSColor colorWithColorSpace:[NSColorSpace sRGBColorSpace] components:rgba count:4];
	CGAffineTransform transform = { [t[0] doubleValue], [t[1] doubleValue], [t[2] doubleValue],
					[t[3] doubleValue], [t[4] doubleValue], [t[5] doubleValue] };
	return [[PKStroke alloc] initWithInk:[[PKInk alloc] initWithInkType:type color:color]
				  strokePath:[[PKStrokePath alloc] initWithControlPoints:points creationDate:date]
				   transform:transform
					mask:mask];
}

/*
 * QUIRK: a drawing is equal only to itself and to what is read from its data. Two drawings with the same strokes are not
 * equal, and neither is the result of a change, even of one that moves nothing. Only adding no strokes gives the same
 * drawing. Evidence: black-box observation with the public API on macOS 26.7.3 (tier 2). Test:
 * tests/src/pencilkit_drawing.swift.
 */
@implementation PKDrawing {
	NSUUID *_identity;
}

- (instancetype)initWithStrokes:(NSArray<PKStroke *> *)strokes identity:(NSUUID *)identity
{
	if ((self = [super init])) {
		_strokes = [strokes copy];
		_identity = identity;
	}
	return self;
}

- (instancetype)initWithStrokes:(NSArray<PKStroke *> *)strokes
{
	return [self initWithStrokes:strokes identity:[NSUUID UUID]];
}

- (instancetype)init
{
	return [self initWithStrokes:@[]];
}

- (instancetype)initWithData:(NSData *)data error:(NSError **)error
{
	id plist = data.length ? [NSPropertyListSerialization propertyListWithData:data options:NSPropertyListImmutable format:NULL error:NULL] : nil;
	NSMutableArray<PKStroke *> *strokes = nil;
	NSUUID *identity = nil;
	if ([plist isKindOfClass:[NSDictionary class]] && [plist[kFormat] isEqual:@(kVersion)] && [plist[@"strokes"] isKindOfClass:[NSArray class]]) {
		NSUInteger budget = data.length;
		strokes = [NSMutableArray array];
		if ([plist[@"identity"] isKindOfClass:[NSString class]])
			identity = [[NSUUID alloc] initWithUUIDString:plist[@"identity"]];
		for (id item in plist[@"strokes"]) {
			PKStroke *stroke = stroke_from_plist(item, &budget);
			if (!stroke) {
				strokes = nil;
				break;
			}
			[strokes addObject:stroke];
		}
	}
	if (!strokes || !identity) {
		if (error)
			*error = [NSError errorWithDomain:NSCocoaErrorDomain code:NSFileReadCorruptFileError userInfo:nil];
		return nil;
	}
	return [self initWithStrokes:strokes identity:identity];
}

- (NSData *)dataRepresentation
{
	NSMutableArray *strokes = [NSMutableArray arrayWithCapacity:_strokes.count];
	for (PKStroke *stroke in _strokes)
		[strokes addObject:plist_from_stroke(stroke)];
	return [NSPropertyListSerialization dataWithPropertyList:@{ kFormat: @(kVersion), @"identity": _identity.UUIDString, @"strokes": strokes }
							  format:NSPropertyListBinaryFormat_v1_0 options:0 error:NULL];
}

+ (BOOL)supportsSecureCoding
{
	return YES;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject:[self dataRepresentation] forKey:@"drawing"];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	NSData *data = [coder decodeObjectOfClass:[NSData class] forKey:@"drawing"];
	return data ? [self initWithData:data error:NULL] : nil;
}

- (id)copyWithZone:(NSZone *)zone
{
	return self;
}

- (BOOL)isEqual:(id)other
{
	return [other isKindOfClass:[PKDrawing class]] && [_identity isEqual:((PKDrawing *)other)->_identity];
}

- (NSUInteger)hash
{
	return _identity.hash;
}

- (CGRect)bounds
{
	CGRect bounds = CGRectNull;
	for (PKStroke *stroke in _strokes)
		bounds = CGRectUnion(bounds, stroke.renderBounds);
	return bounds;
}

- (PKDrawing *)drawingByApplyingTransform:(CGAffineTransform)transform
{
	NSMutableArray<PKStroke *> *strokes = [NSMutableArray arrayWithCapacity:_strokes.count];
	for (PKStroke *stroke in _strokes)
		[strokes addObject:[[PKStroke alloc] initWithInk:stroke.ink strokePath:stroke.path
						       transform:CGAffineTransformConcat(stroke.transform, transform) mask:stroke.mask]];
	return [[PKDrawing alloc] initWithStrokes:strokes];
}

- (PKDrawing *)drawingByAppendingDrawing:(PKDrawing *)drawing
{
	return [self drawingByAppendingStrokes:drawing.strokes];
}

- (PKDrawing *)drawingByAppendingStrokes:(NSArray<PKStroke *> *)strokes
{
	if (strokes.count == 0)
		return self;
	return [[PKDrawing alloc] initWithStrokes:[_strokes arrayByAddingObjectsFromArray:strokes]];
}

@end
