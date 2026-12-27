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

#pragma once

#import <Foundation/Foundation.h>
#import <CoreGraphics/CGGeometry.h>

NS_ASSUME_NONNULL_BEGIN

@class UIImage;

@interface UIImageReaderConfiguration : NSObject <NSCopying>
@property (nonatomic) BOOL prefersHighDynamicRange;
@property (nonatomic) BOOL preparesImagesForDisplay;
/* In pixels; CGSizeZero means the image's own size. */
@property (nonatomic) CGSize preferredThumbnailSize;
@property (nonatomic) CGFloat pixelsPerInch;
@end

@interface UIImageReader : NSObject
+ (instancetype)readerWithConfiguration:(UIImageReaderConfiguration *)configuration;
@property (class, nonatomic, readonly, strong) UIImageReader *defaultReader;
@property (nonatomic, readonly, copy) UIImageReaderConfiguration *configuration;
- (nullable UIImage *)imageWithContentsOfFileURL:(NSURL *)url;
- (nullable UIImage *)imageWithData:(NSData *)data;
- (void)imageWithContentsOfFileURL:(NSURL *)url completion:(void (^)(UIImage *_Nullable))completion;
- (void)imageWithData:(NSData *)data completion:(void (^)(UIImage *_Nullable))completion;
@end

NS_ASSUME_NONNULL_END
