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

#ifndef UIKIT_UICOMMAND_H
#define UIKIT_UICOMMAND_H

#import <UIKit/UIMenuElement.h>
#import <UIKit/UIEvent.h>
#import <UIKit/UIResponder.h>

NS_ASSUME_NONNULL_BEGIN

typedef NSString *UICommandTag;
UIKIT_EXTERN UICommandTag const UICommandTagShare;

@interface UICommandAlternate : NSObject <NSCopying>
+ (instancetype)alternateWithTitle:(NSString *)title action:(SEL)action modifierFlags:(UIKeyModifierFlags)modifierFlags;
@property (nonatomic, readonly) NSString *title;
@property (nonatomic, readonly) SEL action;
@property (nonatomic, readonly) UIKeyModifierFlags modifierFlags;
@end

@interface UICommand : UIMenuElement
+ (instancetype)commandWithTitle:(NSString *)title image:(nullable UIImage *)image action:(SEL)action
                    propertyList:(nullable id)propertyList;
+ (instancetype)commandWithTitle:(NSString *)title image:(nullable UIImage *)image action:(SEL)action
                    propertyList:(nullable id)propertyList alternates:(NSArray<UICommandAlternate *> *)alternates;
@property (nonatomic, copy) NSString *title;
@property (nullable, nonatomic, copy) UIImage *image;
/* Shown in place of the image while the state is on. */
@property (nullable, nonatomic, copy) UIImage *selectedImage;
@property (nullable, nonatomic, copy) NSString *discoverabilityTitle;
@property (nonatomic, readonly) SEL action;
@property (nullable, nonatomic, readonly) id propertyList;
@property (nonatomic, readonly) NSArray<UICommandAlternate *> *alternates;
@property (nonatomic) UIMenuElementAttributes attributes;
@property (nonatomic) UIMenuElementState state;
@property (nonatomic) UIMenuElementRepeatBehavior repeatBehavior;

@end

@interface UIResponder (UIResponderCommands)
- (void)validateCommand:(UICommand *)command;
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UICOMMAND_H */
