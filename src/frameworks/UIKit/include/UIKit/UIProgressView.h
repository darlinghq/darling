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
#ifndef UIKIT_UIPROGRESSVIEW_H
#define UIKIT_UIPROGRESSVIEW_H

#import <UIKit/UIView.h>
#import <UIKit/UIColor.h>
#import <UIKit/UIImage.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, UIProgressViewStyle) {
	UIProgressViewStyleDefault,
	UIProgressViewStyleBar,
};

@interface UIProgressView : UIView
- (instancetype)initWithProgressViewStyle:(UIProgressViewStyle)style;
@property (nonatomic) UIProgressViewStyle progressViewStyle;
@property (nonatomic) float progress;
- (void)setProgress:(float)progress animated:(BOOL)animated;
@property (nullable, nonatomic, strong) NSProgress *observedProgress;
@property (nullable, nonatomic, strong) UIColor *progressTintColor;
@property (nullable, nonatomic, strong) UIColor *trackTintColor;
@property (nullable, nonatomic, strong) UIImage *progressImage;
@property (nullable, nonatomic, strong) UIImage *trackImage;
@end

NS_ASSUME_NONNULL_END

#endif
