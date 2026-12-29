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

#ifndef UIKIT_UIEDITMENUINTERACTION_H
#define UIKIT_UIEDITMENUINTERACTION_H

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <UIKit/UIKitDefines.h>
#import <UIKit/UIInteraction.h>

NS_ASSUME_NONNULL_BEGIN

@class UIEditMenuInteraction, UIEditMenuConfiguration, UIMenu, UIMenuElement;

@protocol UIEditMenuInteractionDelegate <NSObject>
@optional
- (nullable UIMenu *)editMenuInteraction:(UIEditMenuInteraction *)interaction
	menuForConfiguration:(UIEditMenuConfiguration *)configuration
	suggestedActions:(NSArray<UIMenuElement *> *)suggestedActions;
@end

@interface UIEditMenuConfiguration : NSObject
+ (instancetype)configurationWithIdentifier:(nullable id<NSCopying>)identifier sourcePoint:(CGPoint)sourcePoint;
@property (nonatomic, readonly) id<NSCopying> identifier;
@property (nonatomic, readonly) CGPoint sourcePoint;
@end

@interface UIEditMenuInteraction : NSObject <UIInteraction>
- (instancetype)initWithDelegate:(nullable id<UIEditMenuInteractionDelegate>)delegate;
- (void)presentEditMenuWithConfiguration:(UIEditMenuConfiguration *)configuration;
- (void)dismissMenu;
- (void)reloadVisibleMenu;
@end

typedef NS_ENUM(NSInteger, UIEditMenuArrowDirection) {
	UIEditMenuArrowDirectionAutomatic = 0,
	UIEditMenuArrowDirectionUp = 1,
	UIEditMenuArrowDirectionDown = 2,
	UIEditMenuArrowDirectionLeft = 3,
	UIEditMenuArrowDirectionRight = 4,
};

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UIEDITMENUINTERACTION_H */
