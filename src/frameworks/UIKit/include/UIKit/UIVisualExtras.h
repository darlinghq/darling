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
#ifndef UIKIT_UIVISUALEXTRAS_H
#define UIKIT_UIVISUALEXTRAS_H

#import <UIKit/UIView.h>
#import <UIKit/UIVisualEffectView.h>
#import <UIKit/UIVibrancyEffect.h>
#import <UIKit/UIBezierPath.h>
#import <UIKit/UIContentSizeCategory.h>
#import <UIKit/UIFocus.h>
#import <QuartzCore/QuartzCore.h>

NS_ASSUME_NONNULL_BEGIN

@interface UIVibrancyEffect (UIKitCoreStyle)
+ (UIVibrancyEffect *)effectForBlurEffect:(UIBlurEffect *)blurEffect style:(UIVibrancyEffectStyle)style;
@end

/* The content covers the whole view; Darling draws nothing beyond it. */
@interface UIBackgroundExtensionView : UIView
@property (nullable, nonatomic, strong) UIView *contentView;
@property (nonatomic) BOOL automaticallyPlacesContentView;
@end

NS_ASSUME_NONNULL_END

#endif
