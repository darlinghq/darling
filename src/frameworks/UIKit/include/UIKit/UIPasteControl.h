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

#import <UIKit/UIKitDefines.h>
#import <Foundation/Foundation.h>
#import <CoreGraphics/CGGeometry.h>

typedef NS_ENUM(NSUInteger, UIPasteControlDisplayMode) {
	UIPasteControlDisplayModeIconAndLabel = 0,
	UIPasteControlDisplayModeIconOnly = 1,
	UIPasteControlDisplayModeLabelOnly = 2,
	UIPasteControlDisplayModeArrowAndLabel = 3,
};

#import <UIKit/UIControl.h>
#import <UIKit/UIGeometry.h>

NS_ASSUME_NONNULL_BEGIN

@class UIColor;
@protocol UIPasteConfigurationSupporting;

@interface UIPasteControlConfiguration : NSObject <NSSecureCoding, NSCopying>
@property (nonatomic) UIPasteControlDisplayMode displayMode;
/* A UIButtonConfigurationCornerStyle. */
@property (nonatomic) NSInteger cornerStyle;
@property (nonatomic) CGFloat cornerRadius;
@property (nonatomic) UIDirectionalRectEdge imagePlacement;
@property (nullable, nonatomic, strong) UIColor *baseForegroundColor;
@property (nullable, nonatomic, strong) UIColor *baseBackgroundColor;
@end

@interface UIPasteControl : UIControl
- (instancetype)initWithConfiguration:(UIPasteControlConfiguration *)configuration;
@property (nonatomic, readonly) UIPasteControlConfiguration *configuration;
@property (nullable, nonatomic, weak) id<UIPasteConfigurationSupporting> target;
@end

NS_ASSUME_NONNULL_END
