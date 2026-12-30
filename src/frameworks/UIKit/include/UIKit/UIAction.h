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

#ifndef UIKIT_UIACTION_H
#define UIKIT_UIACTION_H

#import <UIKit/UIMenuElement.h>
#import <UIKit/UIControl.h>

NS_ASSUME_NONNULL_BEGIN

@class UIAction;

typedef NSString *UIActionIdentifier NS_TYPED_EXTENSIBLE_ENUM;
typedef void (^UIActionHandler)(__kindof UIAction *action);

@interface UIAction : UIMenuElement
+ (instancetype)actionWithTitle:(NSString *)title image:(nullable UIImage *)image
                     identifier:(nullable UIActionIdentifier)identifier handler:(UIActionHandler)handler;
+ (instancetype)actionWithHandler:(UIActionHandler)handler;
@property (nonatomic, copy) NSString *title;
@property (nullable, nonatomic, copy) UIImage *image;
/* Shown in place of the image while the state is on. */
@property (nullable, nonatomic, copy) UIImage *selectedImage;
@property (nonatomic, readonly) UIActionIdentifier identifier;
@property (nullable, nonatomic, copy) NSString *discoverabilityTitle;
@property (nonatomic) UIMenuElementAttributes attributes;
@property (nonatomic) UIMenuElementState state;
@property (nullable, nonatomic, readonly) id sender;
- (void)performWithSender:(nullable id)sender target:(nullable id)target;
@property (nonatomic) UIMenuElementRepeatBehavior repeatBehavior;

@end

@interface UIControl (UIControlActions)
- (instancetype)initWithFrame:(CGRect)frame primaryAction:(nullable UIAction *)primaryAction;
- (void)addAction:(UIAction *)action forControlEvents:(UIControlEvents)controlEvents;
- (void)removeAction:(UIAction *)action forControlEvents:(UIControlEvents)controlEvents;
- (void)removeActionForIdentifier:(UIActionIdentifier)actionIdentifier forControlEvents:(UIControlEvents)controlEvents;
- (void)sendAction:(UIAction *)action;
@end

FOUNDATION_EXPORT UIActionIdentifier const UIActionNewFromPasteboard;
FOUNDATION_EXPORT UIActionIdentifier const UIActionPaste;
FOUNDATION_EXPORT UIActionIdentifier const UIActionPasteAndGo;
FOUNDATION_EXPORT UIActionIdentifier const UIActionPasteAndMatchStyle;
FOUNDATION_EXPORT UIActionIdentifier const UIActionPasteAndSearch;

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UIACTION_H */
