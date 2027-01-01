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

@class UIScreenshotService, UIWindowScene;

@protocol UIScreenshotServiceDelegate <NSObject>
@optional
- (void)screenshotService:(UIScreenshotService *)screenshotService
    generatePDFRepresentationWithCompletion:(void (^)(NSData *_Nullable PDFData, NSInteger indexOfCurrentPage, CGRect rectInCurrentPage))completionHandler;
@end

@interface UIScreenshotService : NSObject
@property (nullable, nonatomic, weak) id<UIScreenshotServiceDelegate> delegate;
@property (nullable, nonatomic, readonly, weak) UIWindowScene *windowScene;
@end

NS_ASSUME_NONNULL_END
