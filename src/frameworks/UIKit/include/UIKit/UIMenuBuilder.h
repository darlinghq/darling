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

#ifndef UIKIT_UIMENUBUILDER_H
#define UIKIT_UIMENUBUILDER_H

#import <UIKit/UIMenu.h>
#import <UIKit/UIAction.h>
#import <UIKit/UICommand.h>
#import <UIKit/UIResponder.h>

NS_ASSUME_NONNULL_BEGIN

@class UIMenuSystem;

@protocol UIMenuBuilder <NSObject>
@property (nonatomic, readonly) UIMenuSystem *system;
- (nullable UIMenu *)menuForIdentifier:(UIMenuIdentifier)identifier;
- (nullable UIAction *)actionForIdentifier:(UIActionIdentifier)identifier;
- (nullable UICommand *)commandForAction:(SEL)action propertyList:(nullable id)propertyList;
- (void)replaceMenuForIdentifier:(UIMenuIdentifier)replacedIdentifier withMenu:(UIMenu *)replacementMenu;
- (void)replaceChildrenOfMenuForIdentifier:(UIMenuIdentifier)parentIdentifier
                         fromChildrenBlock:(NSArray<UIMenuElement *> *(NS_NOESCAPE ^)(NSArray<UIMenuElement *> *))childrenBlock;
- (void)insertSiblingMenu:(UIMenu *)siblingMenu beforeMenuForIdentifier:(UIMenuIdentifier)siblingIdentifier;
- (void)insertSiblingMenu:(UIMenu *)siblingMenu afterMenuForIdentifier:(UIMenuIdentifier)siblingIdentifier;
- (void)insertChildMenu:(UIMenu *)childMenu atStartOfMenuForIdentifier:(UIMenuIdentifier)parentIdentifier;
- (void)insertChildMenu:(UIMenu *)childMenu atEndOfMenuForIdentifier:(UIMenuIdentifier)parentIdentifier;
- (void)removeMenuForIdentifier:(UIMenuIdentifier)removedIdentifier;
@end

@interface UIMenuSystem : NSObject
@property (class, nonatomic, readonly) UIMenuSystem *mainSystem;
@property (class, nonatomic, readonly) UIMenuSystem *contextSystem;
- (void)setNeedsRebuild;
- (void)setNeedsRevalidate;
@end

@interface UIResponder (UIResponderMenuBuilding)
- (void)buildMenuWithBuilder:(id<UIMenuBuilder>)builder;
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UIMENUBUILDER_H */
