/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel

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
#import <CoreMedia/CoreMedia.h>
#import <CoreVideo/CoreVideo.h>

@class AVAssetWriterInput;

// Appends CVPixelBuffers to a video input (the input encodes them, so its outputSettings are required).
@interface AVAssetWriterInputPixelBufferAdaptor : NSObject {
@private
	id _internal;
}

+ (instancetype)assetWriterInputPixelBufferAdaptorWithAssetWriterInput:(AVAssetWriterInput *)input
	sourcePixelBufferAttributes:(NSDictionary<NSString *, id> *)sourcePixelBufferAttributes;
- (instancetype)initWithAssetWriterInput:(AVAssetWriterInput *)input
	sourcePixelBufferAttributes:(NSDictionary<NSString *, id> *)sourcePixelBufferAttributes;

@property (nonatomic, readonly) AVAssetWriterInput *assetWriterInput;
@property (nonatomic, readonly) NSDictionary<NSString *, id> *sourcePixelBufferAttributes;
// Created on first use, from the source attributes and the size in the input's output settings.
@property (nonatomic, readonly) CVPixelBufferPoolRef pixelBufferPool;

- (BOOL)appendPixelBuffer:(CVPixelBufferRef)pixelBuffer withPresentationTime:(CMTime)presentationTime;

@end
