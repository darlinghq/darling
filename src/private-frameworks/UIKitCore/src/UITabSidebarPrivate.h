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
#ifndef UITabSidebarPrivate_h
#define UITabSidebarPrivate_h
#import "UIKitPrivate.h"
#import "UIKitListsPrivate.h"

@interface UITabSidebarItemRequest (UIKitCoreSidebar)
- (instancetype)_initWithTab:(UITab *)tab action:(UIAction *)action;
@end

/* The view that shows a tab bar controller's sidebar. */
@interface UIKitTabSidebarView : UIView
/* The width it takes from the controller's view. */
+ (CGFloat)occupiedWidth;
- (instancetype)initWithController:(UITabBarController *)controller;
- (CGRect)frameInBounds:(CGRect)bounds;
- (void)reloadTabs;
- (void)reconfigureTab:(UITab *)tab;
- (void)updateSelection;
- (void)scrollToTab:(UITab *)tab;
@end

@interface UITabBarController (UIKitCoreSidebar)
/* The sidebar's view, nil while the controller shows a tab bar. */
- (UIKitTabSidebarView *)_sidebarView;
/* Makes or removes the sidebar's view after a change of mode, visibility or tabs. */
- (void)_updateSidebar;
/* Tells the delegate and the sidebar when another tab is selected. */
- (void)_noteSelectedTab;
/* A choice of the user, which the delegate may refuse. */
- (void)_userSelectedTab:(UITab *)tab;
@end

#endif
