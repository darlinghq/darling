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
#ifndef UIKIT_UIKITBARSPRIVATE_H
#define UIKIT_UIKITBARSPRIVATE_H

#import "UIKitPrivate.h"

@interface UIBarItem (UIKitCoreChanged)
- (void)_changed;
@end

@interface UIBarButtonItem (UIKitCoreBars)
/* Colours the item's view as the bar's appearance says, under the item's own
 * settings. */
- (void)_styleView:(UIView *)view appearance:(nullable UIBarButtonItemAppearance *)appearance;
/* The image a system item is drawn with; nil for those shown as text. */
- (nullable UIImage *)_systemImage;
- (NSInteger)_systemItem;
- (void)_setSystemItem:(NSInteger)item;
/* Runs the primary action, else the target's action, else shows the menu. */
- (void)_activateFromView:(nullable UIView *)view;
@end

@interface UINavigationBar (UIKitCoreBars)
/* The height the bar's items need. */
- (CGFloat)_contentHeight;
@end

/* Whether bar buttons stand on glass, as in programs for macOS 26. */
FOUNDATION_EXPORT BOOL _UIKitBarsHaveGlass(void) __attribute__((visibility("hidden")));

/* Shows a menu below a view. */
FOUNDATION_EXPORT void _UIKitShowBarMenu(UIMenu * _Nonnull menu, UIView * _Nullable view) __attribute__((visibility("hidden")));

@interface UIViewController (UIKitCoreBarContainers)
- (void)_setContainerSafeAreaInsets:(UIEdgeInsets)insets;
/* The scroll view that lies under the bar at an edge: the one set for the
 * edge, else the first subview chain of the controller's view. */
- (nullable UIScrollView *)_barScrollViewForEdge:(NSDirectionalRectEdge)edge;
@end

/* Containers whose bars change with the position of the content. */
@protocol _UIBarContainer
- (void)_updateScrollEdges;
@end

@interface UINavigationBar (UIKitCoreScrollEdge)
- (void)_setAtScrollEdge:(BOOL)atEdge;
@end
@interface UIToolbar (UIKitCoreScrollEdge)
- (void)_setAtScrollEdge:(BOOL)atEdge;
@end
@interface UITabBar (UIKitCoreScrollEdge)
- (void)_setAtScrollEdge:(BOOL)atEdge;
@end

/* Whether content reaches under a bar at an edge: the controller asks for the
 * edge and the bar lets it show through, or the controller includes opaque bars. */
static inline BOOL _UIKitExtendsUnderBar(UIViewController * _Nonnull controller, UIRectEdge edge, BOOL translucent)
{
	return ([controller edgesForExtendedLayout] & edge) != 0
	    && (translucent || [controller extendedLayoutIncludesOpaqueBars]);
}

/* Whether a scroll view's content is at, or does not reach, an edge. */
static inline BOOL _UIKitScrolledToEdge(UIScrollView * _Nonnull view, BOOL bottom)
{
	UIEdgeInsets inset = [view adjustedContentInset];
	if (!bottom)
		return [view contentOffset].y <= -inset.top + 0.5;
	return [view contentOffset].y + [view bounds].size.height - inset.bottom >= [view contentSize].height - 0.5;
}

#endif
