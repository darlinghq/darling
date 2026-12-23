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

#include <Foundation/Foundation.h>
#include <simd/simd.h>
#import <SpriteKit/SKWarpGeometry.h>

// Positions are (columns + 1) * (rows + 1) normalized vertices in row-major order.
// A NULL array stands for vertices spaced evenly from (0, 0) to (1, 1).
NS_ASSUME_NONNULL_BEGIN

@interface SKWarpGeometryGrid : SKWarpGeometry <NSCopying, NSSecureCoding> {
@private
    NSInteger _numberOfColumns;
    NSInteger _numberOfRows;
    NSData *_sourcePositions;
    NSData *_destPositions;
}

// An empty grid: no columns, rows or vertices.
+ (instancetype)grid;
+ (instancetype)gridWithColumns:(NSInteger)cols rows:(NSInteger)rows;
+ (instancetype)gridWithColumns:(NSInteger)cols
                           rows:(NSInteger)rows
                sourcePositions:(nullable const vector_float2 *)sourcePositions
                  destPositions:(nullable const vector_float2 *)destPositions NS_REFINED_FOR_SWIFT;

- (instancetype)initWithColumns:(NSInteger)cols
                           rows:(NSInteger)rows
                sourcePositions:(nullable const vector_float2 *)sourcePositions
                  destPositions:(nullable const vector_float2 *)destPositions NS_REFINED_FOR_SWIFT;

@property (nonatomic, readonly) NSInteger numberOfColumns;
@property (nonatomic, readonly) NSInteger numberOfRows;
@property (nonatomic, readonly) NSInteger vertexCount;

- (vector_float2)sourcePositionAtIndex:(NSInteger)index;
- (vector_float2)destPositionAtIndex:(NSInteger)index;

- (instancetype)gridByReplacingSourcePositions:(nullable const vector_float2 *)sourcePositions NS_REFINED_FOR_SWIFT;
- (instancetype)gridByReplacingDestPositions:(nullable const vector_float2 *)destPositions NS_REFINED_FOR_SWIFT;

@end

NS_ASSUME_NONNULL_END
