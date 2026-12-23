//
// This file is part of Darling.
//
// Copyright (C) 2026 Lubos Dolezel
//
// Darling is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// Darling is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with Darling.  If not, see <http://www.gnu.org/licenses/>.

// Guest test of SKWarpGeometryGrid's vertex storage. Build and run in a guest:
//   clang -framework Foundation -framework SpriteKit tests/src/spritekit_warp_grid.m -o warp && ./warp

#import <SpriteKit/SpriteKit.h>
#include <assert.h>
#include <stdio.h>

static BOOL raises(void (^block)(void), NSExceptionName name)
{
    @try {
        block();
    } @catch (NSException *exception) {
        return [exception.name isEqualToString:name];
    }
    return NO;
}

// Stands in for a grid in an archive whose positions are not data.
@interface CraftedGrid : NSObject <NSCoding>
@end

@implementation CraftedGrid
- (instancetype)initWithCoder:(NSCoder *)coder
{
    return [super init];
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    [coder encodeInteger:1 forKey:@"DarlingColumns"];
    [coder encodeInteger:1 forKey:@"DarlingRows"];
    [coder encodeObject:@[] forKey:@"DarlingSourcePositions"];
    [coder encodeObject:@[] forKey:@"DarlingDestPositions"];
}
@end

int main(void)
{
    @autoreleasepool {
        SKWarpGeometryGrid *grid = [[[SKWarpGeometryGrid alloc] initWithColumns:2 rows:1
                                                                sourcePositions:NULL destPositions:NULL] autorelease];
        assert(grid.numberOfColumns == 2 && grid.numberOfRows == 1 && grid.vertexCount == 6);
        assert(simd_equal([grid sourcePositionAtIndex:1], (vector_float2){0.5f, 0}));
        assert(simd_equal([grid destPositionAtIndex:5], (vector_float2){1, 1}));

        vector_float2 moved[6] = {{0.25f, 0}};
        SKWarpGeometryGrid *replaced = [grid gridByReplacingDestPositions:moved];
        assert(simd_equal([replaced destPositionAtIndex:0], (vector_float2){0.25f, 0}));
        assert(simd_equal([replaced sourcePositionAtIndex:5], (vector_float2){1, 1}));
        assert(simd_equal([grid destPositionAtIndex:0], (vector_float2){0, 0}));

        replaced = [replaced gridByReplacingSourcePositions:moved];
        assert(simd_equal([replaced sourcePositionAtIndex:0], (vector_float2){0.25f, 0}));

        assert([grid isKindOfClass:[SKWarpGeometry class]]);
        // the first vertex of row 1
        assert(simd_equal([grid sourcePositionAtIndex:3], (vector_float2){0, 1}));
        assert([SKWarpGeometryGrid gridWithColumns:1 rows:1].vertexCount == 4);
        assert([SKWarpGeometryGrid grid].vertexCount == 0);
        assert(raises(^{ [SKWarpGeometryGrid gridWithColumns:0 rows:1]; }, NSInvalidArgumentException));
        assert(raises(^{ [SKWarpGeometryGrid gridWithColumns:NSIntegerMax rows:1]; }, NSInvalidArgumentException));
        assert(raises(^{ [grid sourcePositionAtIndex:6]; }, NSRangeException));
        assert(raises(^{ [grid destPositionAtIndex:-1]; }, NSRangeException));

        SKWarpGeometryGrid *copy = [[replaced copy] autorelease];
        assert(copy == replaced);

        NSData *archive = [NSKeyedArchiver archivedDataWithRootObject:replaced requiringSecureCoding:YES error:NULL];
        SKWarpGeometryGrid *decoded = [NSKeyedUnarchiver unarchivedObjectOfClass:[SKWarpGeometryGrid class]
                                                                        fromData:archive error:NULL];
        assert(decoded && decoded != replaced);
        assert(decoded.numberOfColumns == 2 && decoded.numberOfRows == 1 && decoded.vertexCount == 6);
        assert(simd_equal([decoded sourcePositionAtIndex:0], (vector_float2){0.25f, 0}));
        assert(simd_equal([decoded destPositionAtIndex:0], (vector_float2){0.25f, 0}));

        NSKeyedArchiver *crafted = [[[NSKeyedArchiver alloc] initRequiringSecureCoding:NO] autorelease];
        [crafted setClassName:@"SKWarpGeometryGrid" forClass:[CraftedGrid class]];
        [crafted encodeObject:[[[CraftedGrid alloc] init] autorelease] forKey:NSKeyedArchiveRootObjectKey];
        [crafted finishEncoding];
        assert([NSKeyedUnarchiver unarchiveObjectWithData:crafted.encodedData] == nil);
    }
    printf("OK\n");
    return 0;
}
