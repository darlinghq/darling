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

#import <Foundation/Foundation.h>
#import <simd/simd.h>
#import <ModelIO/ModelIOExports.h>

// The layout of the elements of a vertex attribute. The values are those of the public ModelIO header.
typedef NS_ENUM(NSUInteger, MDLVertexFormat) {
    MDLVertexFormatInvalid = 0,
    MDLVertexFormatPackedBit = 0x1000,
    MDLVertexFormatUCharBits = 0x10000,
    MDLVertexFormatCharBits = 0x20000,
    MDLVertexFormatUCharNormalizedBits = 0x30000,
    MDLVertexFormatCharNormalizedBits = 0x40000,
    MDLVertexFormatUShortBits = 0x50000,
    MDLVertexFormatShortBits = 0x60000,
    MDLVertexFormatUShortNormalizedBits = 0x70000,
    MDLVertexFormatShortNormalizedBits = 0x80000,
    MDLVertexFormatUIntBits = 0x90000,
    MDLVertexFormatIntBits = 0xA0000,
    MDLVertexFormatHalfBits = 0xB0000,
    MDLVertexFormatFloatBits = 0xC0000,

    MDLVertexFormatUChar = 0x10001,
    MDLVertexFormatUChar2 = 0x10002,
    MDLVertexFormatUChar3 = 0x10003,
    MDLVertexFormatUChar4 = 0x10004,
    MDLVertexFormatChar = 0x20001,
    MDLVertexFormatChar2 = 0x20002,
    MDLVertexFormatChar3 = 0x20003,
    MDLVertexFormatChar4 = 0x20004,
    MDLVertexFormatUCharNormalized = 0x30001,
    MDLVertexFormatUChar2Normalized = 0x30002,
    MDLVertexFormatUChar3Normalized = 0x30003,
    MDLVertexFormatUChar4Normalized = 0x30004,
    MDLVertexFormatCharNormalized = 0x40001,
    MDLVertexFormatChar2Normalized = 0x40002,
    MDLVertexFormatChar3Normalized = 0x40003,
    MDLVertexFormatChar4Normalized = 0x40004,
    MDLVertexFormatUShort = 0x50001,
    MDLVertexFormatUShort2 = 0x50002,
    MDLVertexFormatUShort3 = 0x50003,
    MDLVertexFormatUShort4 = 0x50004,
    MDLVertexFormatShort = 0x60001,
    MDLVertexFormatShort2 = 0x60002,
    MDLVertexFormatShort3 = 0x60003,
    MDLVertexFormatShort4 = 0x60004,
    MDLVertexFormatUShortNormalized = 0x70001,
    MDLVertexFormatUShort2Normalized = 0x70002,
    MDLVertexFormatUShort3Normalized = 0x70003,
    MDLVertexFormatUShort4Normalized = 0x70004,
    MDLVertexFormatShortNormalized = 0x80001,
    MDLVertexFormatShort2Normalized = 0x80002,
    MDLVertexFormatShort3Normalized = 0x80003,
    MDLVertexFormatShort4Normalized = 0x80004,
    MDLVertexFormatUInt = 0x90001,
    MDLVertexFormatUInt2 = 0x90002,
    MDLVertexFormatUInt3 = 0x90003,
    MDLVertexFormatUInt4 = 0x90004,
    MDLVertexFormatInt = 0xA0001,
    MDLVertexFormatInt2 = 0xA0002,
    MDLVertexFormatInt3 = 0xA0003,
    MDLVertexFormatInt4 = 0xA0004,
    MDLVertexFormatHalf = 0xB0001,
    MDLVertexFormatHalf2 = 0xB0002,
    MDLVertexFormatHalf3 = 0xB0003,
    MDLVertexFormatHalf4 = 0xB0004,
    MDLVertexFormatFloat = 0xC0001,
    MDLVertexFormatFloat2 = 0xC0002,
    MDLVertexFormatFloat3 = 0xC0003,
    MDLVertexFormatFloat4 = 0xC0004,
    MDLVertexFormatInt1010102Normalized = 0xA1004,
    MDLVertexFormatUInt1010102Normalized = 0x91004,
};

MDL_EXPORT
@interface MDLVertexAttribute : NSObject <NSCopying> {
@private
    NSString *_name;
    MDLVertexFormat _format;
    NSUInteger _offset;
    NSUInteger _bufferIndex;
    NSTimeInterval _time;
    vector_float4 _initializationValue;
}

- (instancetype)init;
- (instancetype)initWithName:(NSString *)name
                      format:(MDLVertexFormat)format
                      offset:(NSUInteger)offset
                 bufferIndex:(NSUInteger)bufferIndex;

@property (nonatomic, copy) NSString *name;
@property (nonatomic) MDLVertexFormat format;
@property (nonatomic) NSUInteger offset;
@property (nonatomic) NSUInteger bufferIndex;
@property (nonatomic) NSTimeInterval time;
@property (nonatomic) vector_float4 initializationValue;

@end
