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
#ifndef UIKIT_NSTOOLBAR_UIKITADDITIONS_H
#define UIKIT_NSTOOLBAR_UIKITADDITIONS_H

#import <Foundation/Foundation.h>
#import <AppKit/NSToolbarItem.h>
#import <AppKit/NSMenuToolbarItem.h>
#import <UIKit/UIKitDefines.h>

NS_ASSUME_NONNULL_BEGIN

@class UIView, UIMenu, UIMenuElement, UIBarButtonItem;

UIKIT_EXTERN NSToolbarItemIdentifier const NSToolbarPrimarySidebarTrackingSeparatorItemIdentifier;
UIKIT_EXTERN NSToolbarItemIdentifier const NSToolbarSupplementarySidebarTrackingSeparatorItemIdentifier;

@interface NSToolbarItem (NSToolbarAdditions)
/* A toolbar button with the title or image and the action of the bar button
 * item; custom views are not used. */
+ (instancetype)itemWithItemIdentifier:(NSToolbarItemIdentifier)itemIdentifier barButtonItem:(UIBarButtonItem *)barButtonItem;
@property (nonatomic, nullable, copy) UIMenuElement *itemMenuFormRepresentation;
@end

@interface NSMenuToolbarItem (NSToolbarAdditions)
@property (nonatomic, copy) UIMenu *itemMenu;
@end

/* A toolbar item showing a view.  A click is delivered to a UIControl as
 * touch up inside; other input does not reach the view. */
@interface NSUIViewToolbarItem : NSToolbarItem
- (instancetype)initWithItemIdentifier:(NSToolbarItemIdentifier)identifier uiView:(UIView *)uiView NS_DESIGNATED_INITIALIZER;
@property (nonatomic, strong, setter=setUIView:) UIView *uiView;
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_NSTOOLBAR_UIKITADDITIONS_H */
