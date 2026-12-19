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
#import <ModelIO/MDLNamed.h>

typedef NS_ENUM(NSInteger, MDLTextureChannelEncoding) {
    MDLTextureChannelEncodingUInt8 = 1,
    MDLTextureChannelEncodingUint8 = 1,
    MDLTextureChannelEncodingUInt16 = 2,
    MDLTextureChannelEncodingUint16 = 2,
    MDLTextureChannelEncodingUInt24 = 3,
    MDLTextureChannelEncodingUint24 = 3,
    MDLTextureChannelEncodingUInt32 = 4,
    MDLTextureChannelEncodingUint32 = 4,
    MDLTextureChannelEncodingFloat16 = 0x102,
    MDLTextureChannelEncodingFloat16SR = 0x302,
    MDLTextureChannelEncodingFloat32 = 0x104,
};

// An image: the texels of a 2D texture, or of the six faces of a cube texture.
//
// The texels are stored row by row, each row rowStride bytes, with channelCount channels of the channel encoding. The
// faces of a cube are stored one under the other, in the order +x, -x, +y, -y, +z, -z, so the dimensions of a cube are its
// face size by six times its face size.
@interface MDLTexture : NSObject <MDLNamed>

// The image of a name, searched in the main bundle and, with a bundle, in that one.
+ (instancetype)textureNamed:(NSString *)name;
+ (instancetype)textureNamed:(NSString *)name bundle:(NSBundle *)bundle;

// A cube texture of one image holding the six faces one under the other, or of six images, one for each face.
+ (instancetype)textureCubeWithImagesNamed:(NSArray<NSString *> *)names;
+ (instancetype)textureCubeWithImagesNamed:(NSArray<NSString *> *)names bundle:(NSBundle *)bundle;

- (instancetype)initWithData:(NSData *)pixelData
               topLeftOrigin:(BOOL)topLeftOrigin
                        name:(NSString *)name
                  dimensions:(vector_int2)dimensions
                   rowStride:(NSInteger)rowStride
                channelCount:(NSUInteger)channelCount
             channelEncoding:(MDLTextureChannelEncoding)channelEncoding
                      isCube:(BOOL)isCube;

// The texels, with the first row at the top or at the bottom of the image (each face of a cube is turned over on its own).
- (NSData *)texelDataWithTopLeftOrigin;
- (NSData *)texelDataWithBottomLeftOrigin;

@property (nonatomic, readonly) vector_int2 dimensions;
@property (nonatomic, readonly) NSInteger rowStride;
@property (nonatomic, readonly) NSUInteger channelCount;
@property (nonatomic, readonly) NSUInteger mipLevelCount;
@property (nonatomic, readonly) MDLTextureChannelEncoding channelEncoding;
@property (nonatomic, readonly) BOOL isCube;
@property (nonatomic, readonly) BOOL hasAlphaValues;
@property (nonatomic, copy) NSString *name;

@end
