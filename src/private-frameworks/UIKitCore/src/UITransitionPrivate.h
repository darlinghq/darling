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
#import "UIKitPrivate.h"

/* The transition style of a presented controller: its preferred transition's,
 * else its modalTransitionStyle. */
UIModalTransitionStyle _UIKitTransitionStyle(UIViewController *presented) __attribute__((visibility("hidden")));
UIZoomTransitionOptions * _Nullable _UIKitZoomOptions(UIViewController *presented) __attribute__((visibility("hidden")));
/* Where a zoom transition starts, for a presented view ending at frame. */
BOOL _UIKitZoomFrame(UIViewController *presented, UIViewController * _Nullable source, UIView *container,
                     CGRect frame, CGRect *result) __attribute__((visibility("hidden")));

@interface UIBarButtonItem (UIKitZoomSource)
- (nullable UIView *)_view;
@end
