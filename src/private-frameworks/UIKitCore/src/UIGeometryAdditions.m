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


/* String forms observed from a Mac Catalyst program on macOS 27.3: "{a, b}"
 * with 17 significant digits (affine transforms use square brackets); a string
 * of another shape parses as zeros, or the identity transform. */

#import <UIKit/UIGeometryAdditions.h>

static NSString *stringFromValues(const CGFloat *values, int count, char open, char close)
{
	NSMutableString *string = [NSMutableString stringWithFormat:@"%c", open];
	for (int i = 0; i < count; i++)
		[string appendFormat:@"%@%.17g", i ? @", " : @"", (double)values[i]];
	[string appendFormat:@"%c", close];
	return string;
}

static BOOL valuesFromString(NSString *string, CGFloat *values, int count, unichar open, unichar close)
{
	if (string == nil)
		return NO;
	NSScanner *scanner = [NSScanner scannerWithString:string];
	if (![scanner scanString:[NSString stringWithCharacters:&open length:1] intoString:NULL])
		return NO;
	for (int i = 0; i < count; i++) {
		double value;
		if (i && ![scanner scanString:@"," intoString:NULL])
			return NO;
		if (![scanner scanDouble:&value])
			return NO;
		values[i] = value;
	}
	return [scanner scanString:[NSString stringWithCharacters:&close length:1] intoString:NULL] && scanner.isAtEnd;
}

NSString *NSStringFromCGVector(CGVector v)
{
	return stringFromValues((CGFloat[]){v.dx, v.dy}, 2, '{', '}');
}

NSString *NSStringFromCGAffineTransform(CGAffineTransform t)
{
	return stringFromValues((CGFloat[]){t.a, t.b, t.c, t.d, t.tx, t.ty}, 6, '[', ']');
}

NSString *NSStringFromUIEdgeInsets(UIEdgeInsets i)
{
	return stringFromValues((CGFloat[]){i.top, i.left, i.bottom, i.right}, 4, '{', '}');
}

NSString *NSStringFromDirectionalEdgeInsets(NSDirectionalEdgeInsets i)
{
	return stringFromValues((CGFloat[]){i.top, i.leading, i.bottom, i.trailing}, 4, '{', '}');
}

NSString *NSStringFromUIOffset(UIOffset o)
{
	return stringFromValues((CGFloat[]){o.horizontal, o.vertical}, 2, '{', '}');
}

CGVector CGVectorFromString(NSString *string)
{
	CGFloat v[2];
	if (!valuesFromString(string, v, 2, '{', '}'))
		return (CGVector){0, 0};
	return (CGVector){v[0], v[1]};
}

CGAffineTransform CGAffineTransformFromString(NSString *string)
{
	CGFloat v[6];
	if (!valuesFromString(string, v, 6, '[', ']'))
		return CGAffineTransformIdentity;
	return CGAffineTransformMake(v[0], v[1], v[2], v[3], v[4], v[5]);
}

UIEdgeInsets UIEdgeInsetsFromString(NSString *string)
{
	CGFloat v[4];
	if (!valuesFromString(string, v, 4, '{', '}'))
		return UIEdgeInsetsZero;
	return UIEdgeInsetsMake(v[0], v[1], v[2], v[3]);
}

NSDirectionalEdgeInsets NSDirectionalEdgeInsetsFromString(NSString *string)
{
	CGFloat v[4];
	if (!valuesFromString(string, v, 4, '{', '}'))
		return NSDirectionalEdgeInsetsZero;
	return (NSDirectionalEdgeInsets){v[0], v[1], v[2], v[3]};
}

UIOffset UIOffsetFromString(NSString *string)
{
	CGFloat v[2];
	if (!valuesFromString(string, v, 2, '{', '}'))
		return UIOffsetZero;
	return UIOffsetMake(v[0], v[1]);
}

@implementation NSValue (UIKitGeometry)

+ (NSValue *)valueWithCGPoint:(CGPoint)value
{
	return [NSValue valueWithBytes:&value objCType:@encode(CGPoint)];
}

- (CGPoint)CGPointValue
{
	CGPoint value = {0};
	[self getValue:&value];
	return value;
}

+ (NSValue *)valueWithCGVector:(CGVector)value
{
	return [NSValue valueWithBytes:&value objCType:@encode(CGVector)];
}

- (CGVector)CGVectorValue
{
	CGVector value = {0};
	[self getValue:&value];
	return value;
}

+ (NSValue *)valueWithCGSize:(CGSize)value
{
	return [NSValue valueWithBytes:&value objCType:@encode(CGSize)];
}

- (CGSize)CGSizeValue
{
	CGSize value = {0};
	[self getValue:&value];
	return value;
}

+ (NSValue *)valueWithCGRect:(CGRect)value
{
	return [NSValue valueWithBytes:&value objCType:@encode(CGRect)];
}

- (CGRect)CGRectValue
{
	CGRect value = {0};
	[self getValue:&value];
	return value;
}

+ (NSValue *)valueWithCGAffineTransform:(CGAffineTransform)value
{
	return [NSValue valueWithBytes:&value objCType:@encode(CGAffineTransform)];
}

- (CGAffineTransform)CGAffineTransformValue
{
	CGAffineTransform value = {0};
	[self getValue:&value];
	return value;
}

+ (NSValue *)valueWithUIEdgeInsets:(UIEdgeInsets)value
{
	return [NSValue valueWithBytes:&value objCType:@encode(UIEdgeInsets)];
}

- (UIEdgeInsets)UIEdgeInsetsValue
{
	UIEdgeInsets value = {0};
	[self getValue:&value];
	return value;
}

+ (NSValue *)valueWithDirectionalEdgeInsets:(NSDirectionalEdgeInsets)value
{
	return [NSValue valueWithBytes:&value objCType:@encode(NSDirectionalEdgeInsets)];
}

- (NSDirectionalEdgeInsets)directionalEdgeInsetsValue
{
	NSDirectionalEdgeInsets value = {0};
	[self getValue:&value];
	return value;
}

+ (NSValue *)valueWithUIOffset:(UIOffset)value
{
	return [NSValue valueWithBytes:&value objCType:@encode(UIOffset)];
}

- (UIOffset)UIOffsetValue
{
	UIOffset value = {0};
	[self getValue:&value];
	return value;
}

@end
