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

#ifndef _QLTHUMBNAILREPLY_H_
#define _QLTHUMBNAILREPLY_H_

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>

NS_ASSUME_NONNULL_BEGIN

// The instance variables are declared here for the legacy runtime of the i386 slice.
API_AVAILABLE(macos(10.15))
@interface QLThumbnailReply : NSObject {
@private
    CGSize _contextSize;
    BOOL (^_currentContextDrawingBlock)(void);
    BOOL (^_drawingBlock)(CGContextRef);
    NSURL *_imageFileURL;
    NSString *_extensionBadge;
}

+ (instancetype)replyWithContextSize:(CGSize)contextSize currentContextDrawingBlock:(BOOL (^)(void))drawingBlock;
+ (instancetype)replyWithContextSize:(CGSize)contextSize drawingBlock:(BOOL (^)(CGContextRef context))drawingBlock;
+ (instancetype)replyWithImageFileURL:(NSURL *)fileURL;

@property (nonatomic, copy) NSString *extensionBadge API_AVAILABLE(macos(12.0));

- (instancetype)init NS_UNAVAILABLE;

@end

NS_ASSUME_NONNULL_END

#endif
