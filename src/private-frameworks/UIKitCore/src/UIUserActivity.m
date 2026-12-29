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
#import <objc/runtime.h>

static const void *const activityKey = &activityKey;

@implementation UIResponder (UIUserActivity)

- (NSUserActivity *)userActivity { return objc_getAssociatedObject(self, activityKey); }

/* The activity becomes the current one when assigned. */
- (void)setUserActivity:(NSUserActivity *)activity
{
	NSUserActivity *old = [self userActivity];
	if (old == activity)
		return;
	[old resignCurrent];
	objc_setAssociatedObject(self, activityKey, activity, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	if (activity != nil) {
		[self updateUserActivityState:activity];
		[activity becomeCurrent];
	}
}

- (void)updateUserActivityState:(NSUserActivity *)activity { }
- (void)restoreUserActivityState:(NSUserActivity *)activity { }

@end

@implementation UISceneSession (UIUserActivity)

- (NSUserActivity *)stateRestorationActivity { return objc_getAssociatedObject(self, activityKey); }
- (void)setStateRestorationActivity:(NSUserActivity *)activity
{
	objc_setAssociatedObject(self, activityKey, activity, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

@end
