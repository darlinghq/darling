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

/* The notification names are the symbol names: the documentation types them
 * as NSNotificationName and gives no other value. */
NSNotificationName const UISceneWillConnectNotification = @"UISceneWillConnectNotification";
NSNotificationName const UISceneDidDisconnectNotification = @"UISceneDidDisconnectNotification";
NSNotificationName const UISceneDidActivateNotification = @"UISceneDidActivateNotification";
NSNotificationName const UISceneWillDeactivateNotification = @"UISceneWillDeactivateNotification";
NSNotificationName const UISceneWillEnterForegroundNotification = @"UISceneWillEnterForegroundNotification";
NSNotificationName const UISceneDidEnterBackgroundNotification = @"UISceneDidEnterBackgroundNotification";

@implementation UISceneConnectionOptions

- (instancetype)_initEmpty
{
	return [super init];
}

- (void)_setURLContexts:(NSSet *)contexts userActivities:(NSSet *)activities
{
	objc_setAssociatedObject(self, @selector(URLContexts), contexts, OBJC_ASSOCIATION_COPY_NONATOMIC);
	objc_setAssociatedObject(self, @selector(userActivities), activities, OBJC_ASSOCIATION_COPY_NONATOMIC);
}

- (NSSet *)URLContexts { return objc_getAssociatedObject(self, @selector(URLContexts)) ?: [NSSet set]; }
- (NSString *)sourceApplication { return nil; }
- (NSString *)handoffUserActivityType { return nil; }
- (NSSet *)userActivities { return objc_getAssociatedObject(self, @selector(userActivities)) ?: [NSSet set]; }
- (UIApplicationShortcutItem *)shortcutItem { return nil; }

@end

@implementation UISceneSession {
	__weak UIScene *_scene;
	UISceneSessionRole _role;
	UISceneConfiguration *_configuration;
	NSString *_persistentIdentifier;
}

@synthesize userInfo = _userInfo;

+ (BOOL)supportsSecureCoding
{
	return YES;
}

- (instancetype)_initWithRole:(UISceneSessionRole)role configuration:(UISceneConfiguration *)configuration
{
	if ((self = [super init])) {
		_role = [role copy];
		_configuration = [configuration copy];
		_persistentIdentifier = [[NSUUID UUID] UUIDString];
	}
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super init])) {
		_role = [coder decodeObjectOfClass:[NSString class] forKey:@"role"] ?: UIWindowSceneSessionRoleApplication;
		_persistentIdentifier = [coder decodeObjectOfClass:[NSString class] forKey:@"persistentIdentifier"]
		                        ?: [[NSUUID UUID] UUIDString];
		_configuration = [UISceneConfiguration configurationWithName:nil sessionRole:_role];
	}
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject:_role forKey:@"role"];
	[coder encodeObject:_persistentIdentifier forKey:@"persistentIdentifier"];
}

- (UIScene *)scene { return _scene; }
- (void)_setScene:(UIScene *)scene { _scene = scene; }
- (UISceneSessionRole)role { return _role; }
- (UISceneConfiguration *)configuration { return [_configuration copy]; }
- (NSString *)persistentIdentifier { return _persistentIdentifier; }

@end

@implementation UIScene {
	UISceneSession *_session;
	UISceneActivationState _activationState;
	NSString *_title;
}

@synthesize delegate = _delegate;

- (instancetype)initWithSession:(UISceneSession *)session connectionOptions:(UISceneConnectionOptions *)connectionOptions
{
	if ((self = [super init])) {
		_session = session;
		_activationState = UISceneActivationStateUnattached;
		[session _setScene:self];
	}
	return self;
}

- (UISceneSession *)session { return _session; }
- (UISceneActivationState)activationState { return _activationState; }
- (NSString *)title { return _title ?: @""; }
- (void)setTitle:(NSString *)title { _title = [title copy]; }

/* The next responder of a scene is the application. */
- (UIResponder *)nextResponder
{
	return [UIApplication sharedApplication];
}

/* Moves through the documented state sequence (unattached or background ->
 * foreground inactive -> foreground active, and back), telling the delegate
 * and posting the notification for each step. */
- (void)_setActivationState:(UISceneActivationState)target
{
	NSNotificationCenter *center = [NSNotificationCenter defaultCenter];
	id<UISceneDelegate> delegate = _delegate;
	/* A scene leaves the foreground before it is detached; there are no
	 * calls for the detaching itself. */
	if (target == UISceneActivationStateUnattached) {
		if (_activationState != UISceneActivationStateUnattached)
			[self _setActivationState:UISceneActivationStateBackground];
		_activationState = UISceneActivationStateUnattached;
		return;
	}
	while (_activationState != target) {
		switch (_activationState) {
		case UISceneActivationStateUnattached:
		case UISceneActivationStateBackground:
			if ([delegate respondsToSelector:@selector(sceneWillEnterForeground:)])
				[delegate sceneWillEnterForeground:self];
			[center postNotificationName:UISceneWillEnterForegroundNotification object:self];
			_activationState = UISceneActivationStateForegroundInactive;
			break;
		case UISceneActivationStateForegroundInactive:
			if (target == UISceneActivationStateForegroundActive) {
				_activationState = UISceneActivationStateForegroundActive;
				if ([delegate respondsToSelector:@selector(sceneDidBecomeActive:)])
					[delegate sceneDidBecomeActive:self];
				[center postNotificationName:UISceneDidActivateNotification object:self];
			} else {
				_activationState = UISceneActivationStateBackground;
				if ([delegate respondsToSelector:@selector(sceneDidEnterBackground:)])
					[delegate sceneDidEnterBackground:self];
				[center postNotificationName:UISceneDidEnterBackgroundNotification object:self];
			}
			break;
		case UISceneActivationStateForegroundActive:
			if ([delegate respondsToSelector:@selector(sceneWillResignActive:)])
				[delegate sceneWillResignActive:self];
			[center postNotificationName:UISceneWillDeactivateNotification object:self];
			_activationState = UISceneActivationStateForegroundInactive;
			break;
		}
	}
}

@end
