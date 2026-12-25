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
/*
 * View controllers whose interface is a native panel.  Presenting one adds no
 * views: its presentation controller asks it to show the panel.  Used by
 * UIKitCore and by the ShareSheet and PrintKitUI frameworks.
 */
#ifndef UIKITCORE_UIKITPANELPRIVATE_H
#define UIKITCORE_UIKITPANELPRIVATE_H

#import "UIKitPrivate.h"

NS_ASSUME_NONNULL_BEGIN

@protocol _UIPanelController <NSObject>
/* The presentation is complete: show the native panel. */
- (void)_runPanel;
@optional
/* The application dismissed the controller while its panel may be up. */
- (void)_cancelPanel;
@end

__attribute__((visibility("default")))
@interface _UIPanelPresentationController : UIPresentationController
- (instancetype)_initWithPanelController:(UIViewController<_UIPanelController> *)controller;
@end

/* Dismisses controller if it is presented, then calls then. */
FOUNDATION_EXPORT void _UIKitDismissPanelController(UIViewController *controller, void (^ _Nullable then)(void));

/* A source rectangle in the coordinates of its window; CGRectNull for none. */
FOUNDATION_EXPORT CGRect _UIKitAnchorRect(UIView * _Nullable view, CGRect rect, UIBarButtonItem * _Nullable item);

NS_ASSUME_NONNULL_END

#endif
