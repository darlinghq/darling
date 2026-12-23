/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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

#import <SpriteKit/SKWarpGeometryGrid.h>

// The length of the position arrays, or NO if the size is not a grid or does not fit.
static BOOL positionsLength(NSInteger cols, NSInteger rows, NSUInteger *length)
{
    NSUInteger count;
    return cols >= 1 && rows >= 1
        && !__builtin_mul_overflow((NSUInteger)cols + 1, (NSUInteger)rows + 1, &count)
        && !__builtin_mul_overflow(count, sizeof(vector_float2), length);
}

@implementation SKWarpGeometryGrid

// The i386 runtime does not synthesize properties by itself.
@synthesize numberOfColumns = _numberOfColumns;
@synthesize numberOfRows = _numberOfRows;

+ (instancetype)grid
{
    return [[[self alloc] init] autorelease];
}

+ (instancetype)gridWithColumns:(NSInteger)cols rows:(NSInteger)rows
{
    return [self gridWithColumns:cols rows:rows sourcePositions:NULL destPositions:NULL];
}

+ (instancetype)gridWithColumns:(NSInteger)cols
                           rows:(NSInteger)rows
                sourcePositions:(const vector_float2 *)sourcePositions
                  destPositions:(const vector_float2 *)destPositions
{
    return [[[self alloc] initWithColumns:cols
                                     rows:rows
                          sourcePositions:sourcePositions
                            destPositions:destPositions] autorelease];
}

- (instancetype)initWithColumns:(NSInteger)cols
                           rows:(NSInteger)rows
                sourcePositions:(const vector_float2 *)sourcePositions
                  destPositions:(const vector_float2 *)destPositions
{
    if (!(self = [super init])) {
        return nil;
    }
    NSUInteger length;
    if (!positionsLength(cols, rows, &length)) {
        [self release];
        [NSException raise:NSInvalidArgumentException
                    format:@"invalid SKWarpGeometryGrid size %ld x %ld", (long)cols, (long)rows];
    }
    _numberOfColumns = cols;
    _numberOfRows = rows;

    NSMutableData *identity = [NSMutableData dataWithLength:length];
    if (!identity) {
        [self release];
        [NSException raise:NSMallocException format:@"no memory for %lu bytes of positions", (unsigned long)length];
    }
    vector_float2 *vertex = identity.mutableBytes;
    for (NSInteger row = 0; row <= rows; row++) {
        for (NSInteger col = 0; col <= cols; col++) {
            *vertex++ = (vector_float2){(float)col / cols, (float)row / rows};
        }
    }
    _sourcePositions = [(sourcePositions ? [NSData dataWithBytes:sourcePositions length:length] : identity) copy];
    _destPositions = [(destPositions ? [NSData dataWithBytes:destPositions length:length] : identity) copy];
    return self;
}

- (void)dealloc
{
    [_sourcePositions release];
    [_destPositions release];
    [super dealloc];
}

- (id)copyWithZone:(NSZone *)zone
{
    return [self retain];
}

+ (BOOL)supportsSecureCoding
{
    return YES;
}

// The keys are Darling's own: archives made on macOS are not readable.
- (void)encodeWithCoder:(NSCoder *)coder
{
    [coder encodeInteger:_numberOfColumns forKey:@"DarlingColumns"];
    [coder encodeInteger:_numberOfRows forKey:@"DarlingRows"];
    [coder encodeObject:_sourcePositions forKey:@"DarlingSourcePositions"];
    [coder encodeObject:_destPositions forKey:@"DarlingDestPositions"];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    if (!(self = [super init])) {
        return nil;
    }
    if (![coder containsValueForKey:@"DarlingColumns"]) {
        [self release];
        return nil;
    }
    _numberOfColumns = [coder decodeIntegerForKey:@"DarlingColumns"];
    _numberOfRows = [coder decodeIntegerForKey:@"DarlingRows"];
    NSData *source = [coder decodeObjectOfClass:[NSData class] forKey:@"DarlingSourcePositions"];
    NSData *dest = [coder decodeObjectOfClass:[NSData class] forKey:@"DarlingDestPositions"];
    // A coder without secure coding returns whatever class the archive names.
    if ((source && ![source isKindOfClass:[NSData class]]) || (dest && ![dest isKindOfClass:[NSData class]])) {
        [self release];
        return nil;
    }
    _sourcePositions = [source copy];
    _destPositions = [dest copy];

    NSUInteger length = 0;
    BOOL empty = _numberOfColumns == 0 && _numberOfRows == 0;
    if ((!empty && !positionsLength(_numberOfColumns, _numberOfRows, &length))
        || _sourcePositions.length != length || _destPositions.length != length) {
        [self release];
        return nil;
    }
    return self;
}

- (NSInteger)vertexCount
{
    return _sourcePositions.length / sizeof(vector_float2);
}

- (vector_float2)positionAtIndex:(NSInteger)index in:(NSData *)positions
{
    if (index < 0 || index >= self.vertexCount) {
        [NSException raise:NSRangeException format:@"vertex index %ld out of range", (long)index];
    }
    return ((const vector_float2 *)positions.bytes)[index];
}

- (vector_float2)sourcePositionAtIndex:(NSInteger)index
{
    return [self positionAtIndex:index in:_sourcePositions];
}

- (vector_float2)destPositionAtIndex:(NSInteger)index
{
    return [self positionAtIndex:index in:_destPositions];
}

- (instancetype)gridByReplacingSourcePositions:(const vector_float2 *)sourcePositions
{
    return [[[[self class] alloc] initWithColumns:_numberOfColumns
                                             rows:_numberOfRows
                                  sourcePositions:sourcePositions
                                    destPositions:_destPositions.bytes] autorelease];
}

- (instancetype)gridByReplacingDestPositions:(const vector_float2 *)destPositions
{
    return [[[[self class] alloc] initWithColumns:_numberOfColumns
                                             rows:_numberOfRows
                                  sourcePositions:_sourcePositions.bytes
                                    destPositions:destPositions] autorelease];
}

@end
