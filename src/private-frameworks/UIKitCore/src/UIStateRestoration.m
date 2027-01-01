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

/* Strings read from a Mac Catalyst process on macOS 27.3. */
NSString *const UIStateRestorationViewControllerStoryboardKey = @"UIStateRestorationViewControllerStoryboard";
NSString *const UIApplicationStateRestorationBundleVersionKey = @"UIApplicationStateRestorationBundleVersion";
NSString *const UIApplicationStateRestorationUserInterfaceIdiomKey = @"UIApplicationStateRestorationUserInterfaceIdiom";
NSString *const UIApplicationStateRestorationTimestampKey = @"UIApplicationStateRestorationTimestamp";
NSString *const UIApplicationStateRestorationSystemVersionKey = @"UIApplicationStateRestorationSystemVersion";

static const void *const identifierKey = &identifierKey;
static const void *const classKey = &classKey;

@implementation UIViewController (UIStateRestoration)

- (NSString *)restorationIdentifier { return objc_getAssociatedObject(self, identifierKey); }
- (void)setRestorationIdentifier:(NSString *)identifier
{
	objc_setAssociatedObject(self, identifierKey, identifier, OBJC_ASSOCIATION_COPY_NONATOMIC);
}
- (Class<UIViewControllerRestoration>)restorationClass { return objc_getAssociatedObject(self, classKey); }
- (void)setRestorationClass:(Class<UIViewControllerRestoration>)restorationClass
{
	objc_setAssociatedObject(self, classKey, restorationClass, OBJC_ASSOCIATION_ASSIGN);
}
- (void)encodeRestorableStateWithCoder:(NSCoder *)coder { }
- (void)decodeRestorableStateWithCoder:(NSCoder *)coder { }
- (void)applicationFinishedRestoringState { }

@end

@implementation UIView (UIStateRestoration)

- (NSString *)restorationIdentifier { return objc_getAssociatedObject(self, identifierKey); }
- (void)setRestorationIdentifier:(NSString *)identifier
{
	objc_setAssociatedObject(self, identifierKey, identifier, OBJC_ASSOCIATION_COPY_NONATOMIC);
}
- (void)encodeRestorableStateWithCoder:(NSCoder *)coder { }
- (void)decodeRestorableStateWithCoder:(NSCoder *)coder { }

@end

@implementation UIApplication (UIStateRestoration)

/* Objects are held weakly: registering does not keep them alive. */
+ (NSMapTable<NSString *, id> *)_registeredStateObjects
{
	static NSMapTable *objects;
	static dispatch_once_t once;
	dispatch_once(&once, ^{ objects = [NSMapTable strongToWeakObjectsMapTable]; });
	return objects;
}

+ (void)registerObjectForStateRestoration:(id<UIStateRestoring>)object restorationIdentifier:(NSString *)identifier
{
	NSMapTable *objects = [self _registeredStateObjects];
	@synchronized(objects) {
		[objects setObject:object forKey:identifier];
	}
}

- (void)extendStateRestoration { _UIKitExtendStateRestoration(1); }
- (void)completeStateRestoration { _UIKitExtendStateRestoration(-1); }
- (void)ignoreSnapshotOnNextApplicationLaunch { }

@end
