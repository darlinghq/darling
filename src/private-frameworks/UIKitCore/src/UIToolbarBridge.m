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
#import "UIInputPrivate.h"
#import "UINSBridge.h"
#import <objc/runtime.h>

NSString * _Nullable _UIKitBarItemTitle(id item) { return [(UIBarButtonItem *)item title]; }
CGImageRef _UIKitBarItemImage(id item) { return [[(UIBarButtonItem *)item image] CGImage]; }
BOOL _UIKitBarItemEnabled(id item) { return [(UIBarButtonItem *)item isEnabled]; }

void _UIKitBarItemPerform(id item)
{
	UIBarButtonItem *barItem = item;
	if ([barItem action] != NULL)
		[[UIApplication sharedApplication] sendAction:[barItem action] to:[barItem target] from:barItem forEvent:nil];
}

CALayer *_UIKitViewLayer(id view) { return [(UIView *)view layer]; }
CGSize _UIKitViewSize(id view) { return [(UIView *)view bounds].size; }

void _UIKitViewClicked(id view)
{
	if ([view isKindOfClass:[UIControl class]] && [(UIControl *)view isEnabled])
		[(UIControl *)view sendActionsForControlEvents:UIControlEventTouchUpInside];
}

NSArray<UIMHMenuItem *> *_UIKitMenuElementItems(NSArray *elements)
{
	return _UIKitMenuItems(elements, _UIKitCurrentFirstResponder() ?: [UIApplication sharedApplication]);
}

static const void *const touchBarKey = &touchBarKey;

@implementation UIResponder (NSTouchBarProvider)

- (NSTouchBar *)touchBar
{
	id bar = objc_getAssociatedObject(self, touchBarKey);
	if (bar == nil) {
		bar = [self makeTouchBar];
		if (bar != nil)
			objc_setAssociatedObject(self, touchBarKey, bar, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	return bar;
}

- (void)setTouchBar:(NSTouchBar *)bar
{
	objc_setAssociatedObject(self, touchBarKey, bar, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

- (NSTouchBar *)makeTouchBar { return nil; }

@end

@implementation UIViewController (NSTouchBarProvider)

- (UIViewController *)childViewControllerForTouchBar { return nil; }

/* There is no Touch Bar to redraw: the cached bar is made again when asked. */
- (void)setNeedsTouchBarUpdate
{
	objc_setAssociatedObject(self, touchBarKey, nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

@end
