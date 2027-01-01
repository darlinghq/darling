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
/*
 * NSCoder (UIGeometryKeyedCoding).  A keyed archiver stores geometry as the
 * strings of NSStringFromCGRect() and friends ("{{x, y}, {w, h}}").  The nibs
 * ibtool compiles store it as a data value whose first byte is the element
 * type (7 for doubles, 6 for floats, the NIBArchive value type codes) followed
 * by the elements in declaration order; this was read off ibtool output (see
 * tests/fixtures/uikit-nib/README.md).  Decoding accepts either form.
 */
#import "UIKitPrivate.h"
#import <UIKit/UIViewLayout.h>
#import <UIFoundation/UINibEncoder.h>

enum { UINibGeometryFloat = 6, UINibGeometryDouble = 7 };

/* Reads count numbers into out; NO when the key holds nothing usable. */
static BOOL decodeNumbers(NSCoder *coder, NSString *key, double *out, NSUInteger count)
{
	for (NSUInteger i = 0; i < count; i++)
		out[i] = 0;
	if (![coder allowsKeyedCoding] || ![coder containsValueForKey:key])
		return NO;

	id object = nil;
	@try {
		object = [coder decodeObjectForKey:key];
	} @catch (NSException *exception) {
		object = nil;
	}
	if ([object isKindOfClass:[NSString class]]) {
		/* The string forms nest braces; the numbers come in the same order. */
		NSScanner *scanner = [NSScanner scannerWithString:object];
		NSCharacterSet *skip = [NSCharacterSet characterSetWithCharactersInString:@"{}, \t\n"];
		[scanner setCharactersToBeSkipped:skip];
		for (NSUInteger i = 0; i < count; i++) {
			double value;
			if (![scanner scanDouble:&value])
				return i > 0;
			out[i] = value;
		}
		return YES;
	}
	if ([object isKindOfClass:[NSNumber class]] && count == 1) {
		out[0] = [object doubleValue];
		return YES;
	}

	NSUInteger length = 0;
	const uint8_t *bytes = NULL;
	if ([object isKindOfClass:[NSData class]]) {
		bytes = [object bytes];
		length = [object length];
	} else if (object == nil) {
		bytes = [coder decodeBytesForKey:key returnedLength:&length];
	}
	if (bytes == NULL || length < 1)
		return NO;
	if (bytes[0] == UINibGeometryDouble) {
		NSUInteger n = MIN(count, (length - 1) / sizeof(double));
		for (NSUInteger i = 0; i < n; i++) {
			double value;
			memcpy(&value, bytes + 1 + i * sizeof(double), sizeof(double));
			out[i] = value;
		}
		return n > 0;
	}
	if (bytes[0] == UINibGeometryFloat) {
		NSUInteger n = MIN(count, (length - 1) / sizeof(float));
		for (NSUInteger i = 0; i < n; i++) {
			float value;
			memcpy(&value, bytes + 1 + i * sizeof(float), sizeof(float));
			out[i] = value;
		}
		return n > 0;
	}
	return NO;
}

static void encodeNumbers(NSCoder *coder, NSString *key, const double *values, NSUInteger count, NSString *string)
{
	if ([coder isKindOfClass:[UINibEncoder class]]) {
		NSMutableData *data = [NSMutableData dataWithCapacity:1 + count * sizeof(double)];
		uint8_t type = UINibGeometryDouble;
		[data appendBytes:&type length:1];
		for (NSUInteger i = 0; i < count; i++)
			[data appendBytes:&values[i] length:sizeof(double)];
		[coder encodeBytes:[data bytes] length:[data length] forKey:key];
		return;
	}
	[coder encodeObject:string forKey:key];
}

static NSString *formatNumbers(NSString *format, const double *v, NSUInteger count)
{
	/* The format uses %@ for each number, written with %.17g. */
	NSMutableArray *parts = [NSMutableArray array];
	for (NSUInteger i = 0; i < count; i++)
		[parts addObject:[NSString stringWithFormat:@"%.17g", v[i]]];
	NSMutableString *result = [NSMutableString string];
	NSUInteger next = 0;
	for (NSUInteger i = 0; i < [format length]; i++) {
		unichar c = [format characterAtIndex:i];
		if (c == '#' && next < count)
			[result appendString:parts[next++]];
		else
			[result appendFormat:@"%C", c];
	}
	return result;
}

@implementation NSCoder (UIGeometryKeyedCoding)

- (void)encodeCGPoint:(CGPoint)point forKey:(NSString *)key
{
	double v[2] = { point.x, point.y };
	encodeNumbers(self, key, v, 2, formatNumbers(@"{#, #}", v, 2));
}

- (void)encodeCGVector:(CGVector)vector forKey:(NSString *)key
{
	double v[2] = { vector.dx, vector.dy };
	encodeNumbers(self, key, v, 2, formatNumbers(@"{#, #}", v, 2));
}

- (void)encodeCGSize:(CGSize)size forKey:(NSString *)key
{
	double v[2] = { size.width, size.height };
	encodeNumbers(self, key, v, 2, formatNumbers(@"{#, #}", v, 2));
}

- (void)encodeCGRect:(CGRect)rect forKey:(NSString *)key
{
	double v[4] = { rect.origin.x, rect.origin.y, rect.size.width, rect.size.height };
	encodeNumbers(self, key, v, 4, formatNumbers(@"{{#, #}, {#, #}}", v, 4));
}

- (void)encodeCGAffineTransform:(CGAffineTransform)t forKey:(NSString *)key
{
	double v[6] = { t.a, t.b, t.c, t.d, t.tx, t.ty };
	encodeNumbers(self, key, v, 6, formatNumbers(@"[#, #, #, #, #, #]", v, 6));
}

- (void)encodeUIEdgeInsets:(UIEdgeInsets)insets forKey:(NSString *)key
{
	double v[4] = { insets.top, insets.left, insets.bottom, insets.right };
	encodeNumbers(self, key, v, 4, formatNumbers(@"{#, #, #, #}", v, 4));
}

- (void)encodeUIOffset:(UIOffset)offset forKey:(NSString *)key
{
	double v[2] = { offset.horizontal, offset.vertical };
	encodeNumbers(self, key, v, 2, formatNumbers(@"{#, #}", v, 2));
}

- (CGPoint)decodeCGPointForKey:(NSString *)key
{
	double v[2];
	decodeNumbers(self, key, v, 2);
	return CGPointMake(v[0], v[1]);
}

- (CGVector)decodeCGVectorForKey:(NSString *)key
{
	double v[2];
	decodeNumbers(self, key, v, 2);
	CGVector vector = { v[0], v[1] };
	return vector;
}

- (CGSize)decodeCGSizeForKey:(NSString *)key
{
	double v[2];
	decodeNumbers(self, key, v, 2);
	return CGSizeMake(v[0], v[1]);
}

- (CGRect)decodeCGRectForKey:(NSString *)key
{
	double v[4];
	decodeNumbers(self, key, v, 4);
	return CGRectMake(v[0], v[1], v[2], v[3]);
}

/* A missing transform decodes as the identity, not as all zeros. */
- (CGAffineTransform)decodeCGAffineTransformForKey:(NSString *)key
{
	double v[6];
	if (!decodeNumbers(self, key, v, 6))
		return CGAffineTransformIdentity;
	return CGAffineTransformMake(v[0], v[1], v[2], v[3], v[4], v[5]);
}

- (UIEdgeInsets)decodeUIEdgeInsetsForKey:(NSString *)key
{
	double v[4];
	decodeNumbers(self, key, v, 4);
	return UIEdgeInsetsMake(v[0], v[1], v[2], v[3]);
}

- (UIOffset)decodeUIOffsetForKey:(NSString *)key
{
	double v[2];
	decodeNumbers(self, key, v, 2);
	return UIOffsetMake(v[0], v[1]);
}

@end

@implementation NSCoder (UIGeometryKeyedCodingDirectional)

- (void)encodeDirectionalEdgeInsets:(NSDirectionalEdgeInsets)insets forKey:(NSString *)key
{
	double v[4] = { insets.top, insets.leading, insets.bottom, insets.trailing };
	encodeNumbers(self, key, v, 4, formatNumbers(@"{#, #, #, #}", v, 4));
}

- (NSDirectionalEdgeInsets)decodeDirectionalEdgeInsetsForKey:(NSString *)key
{
	double v[4];
	decodeNumbers(self, key, v, 4);
	NSDirectionalEdgeInsets insets = { v[0], v[1], v[2], v[3] };
	return insets;
}

@end
