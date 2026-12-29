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

#ifndef UIKIT_UITOOLTIPINTERACTION_H
#define UIKIT_UITOOLTIPINTERACTION_H

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <UIKit/UIKitDefines.h>
#import <UIKit/UIInteraction.h>

NS_ASSUME_NONNULL_BEGIN

@class UIToolTipInteraction, UIToolTipConfiguration;

@protocol UIToolTipInteractionDelegate <NSObject>
@optional
- (nullable UIToolTipConfiguration *)toolTipInteraction:(UIToolTipInteraction *)interaction
	configurationAtPoint:(CGPoint)point;
@end

@interface UIToolTipConfiguration : NSObject
+ (instancetype)configurationWithToolTip:(NSString *)toolTip;
+ (instancetype)configurationWithToolTip:(NSString *)toolTip inRect:(CGRect)sourceRect;
@end

@interface UIToolTipInteraction : NSObject <UIInteraction>
- (instancetype)init;
- (instancetype)initWithDefaultToolTip:(NSString *)defaultToolTip;
@property (nullable, nonatomic, copy) NSString *defaultToolTip;
@property (nonatomic, weak, nullable) id<UIToolTipInteractionDelegate> delegate;
@property (nonatomic, getter=isEnabled) BOOL enabled;
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UITOOLTIPINTERACTION_H */
