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

NSErrorDomain const UISceneErrorDomain = @"UISceneErrorDomain";
/* The external display roles share one string, as read from a Mac Catalyst
 * process on macOS 27.3. */
UISceneSessionRole const UIWindowSceneSessionRoleExternalDisplay = @"UIWindowSceneSessionRoleExternalDisplayNonInteractive";
UISceneSessionRole const UIWindowSceneSessionRoleExternalDisplayNonInteractive = @"UIWindowSceneSessionRoleExternalDisplayNonInteractive";

static id associated(id object, const void *key, id (^make)(void))
{
	id value = objc_getAssociatedObject(object, key);
	if (value == nil && make != nil) {
		value = make();
		objc_setAssociatedObject(object, key, value, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	return value;
}

@implementation UISceneActivationRequestOptions
@end

@implementation UIWindowSceneActivationRequestOptions
@end

@implementation UISceneDestructionRequestOptions
@end

@implementation UIWindowSceneDestructionRequestOptions
- (instancetype)init
{
	if ((self = [super init]))
		_windowDismissalAnimation = UIWindowSceneDismissalAnimationStandard;
	return self;
}
@end

@implementation UISceneSessionActivationRequest {
	UISceneSessionRole _role;
	UISceneSession *_session;
}

- (instancetype)initWithRole:(UISceneSessionRole)role session:(UISceneSession *)session
{
	if ((self = [super init])) {
		_role = [role copy];
		_session = session;
	}
	return self;
}

+ (instancetype)request { return [self requestWithRole:UIWindowSceneSessionRoleApplication]; }
+ (instancetype)requestWithRole:(UISceneSessionRole)role { return [[self alloc] initWithRole:role session:nil]; }
+ (instancetype)requestWithSession:(UISceneSession *)session
{
	return [[self alloc] initWithRole:[session role] session:session];
}
- (UISceneSessionRole)role { return _role; }
- (UISceneSession *)session { return _session; }

@end

@implementation UISceneActivationConditions

+ (BOOL)supportsSecureCoding { return YES; }

/* The defaults were read from a Mac Catalyst process on macOS 27.3. */
- (instancetype)init
{
	if ((self = [super init])) {
		_canActivateForTargetContentIdentifierPredicate = [NSPredicate predicateWithValue:YES];
		_prefersToActivateForTargetContentIdentifierPredicate = [NSPredicate predicateWithValue:NO];
	}
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [self init])) {
		NSPredicate *can = [coder decodeObjectOfClass:[NSPredicate class] forKey:@"canActivate"];
		NSPredicate *prefers = [coder decodeObjectOfClass:[NSPredicate class] forKey:@"prefersToActivate"];
		if (can != nil)
			_canActivateForTargetContentIdentifierPredicate = can;
		if (prefers != nil)
			_prefersToActivateForTargetContentIdentifierPredicate = prefers;
	}
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject:_canActivateForTargetContentIdentifierPredicate forKey:@"canActivate"];
	[coder encodeObject:_prefersToActivateForTargetContentIdentifierPredicate forKey:@"prefersToActivate"];
}

@end

@implementation UISceneOpenURLOptions
- (instancetype)_initEmpty { return [super init]; }
- (NSString *)sourceApplication { return nil; }
- (id)annotation { return nil; }
- (BOOL)openInPlace { return NO; }
@end

@implementation UIOpenURLContext {
	NSURL *_URL;
	UISceneOpenURLOptions *_options;
}

- (instancetype)_initWithURL:(NSURL *)url
{
	if ((self = [super init])) {
		_URL = [url copy];
		_options = [[UISceneOpenURLOptions alloc] _initEmpty];
	}
	return self;
}

- (NSURL *)URL { return _URL; }
- (UISceneOpenURLOptions *)options { return _options; }

@end

@implementation UISceneOpenExternalURLOptions
@end

@implementation UIApplication (UISceneRequests)

static NSError *sceneError(UISceneErrorCode code)
{
	return [NSError errorWithDomain:UISceneErrorDomain code:code userInfo:nil];
}

static void report(void (^handler)(NSError *), UISceneErrorCode code)
{
	if (handler != nil)
		dispatch_async(dispatch_get_main_queue(), ^{ handler(sceneError(code)); });
}

/* Activating a connected session brings its window forward; a request for a
 * new one connects another scene when the manifest allows several. */
- (void)requestSceneSessionActivation:(UISceneSession *)session userActivity:(NSUserActivity *)activity
    options:(UISceneActivationRequestOptions *)options errorHandler:(void (^)(NSError *))errorHandler
{
	[self _activateSession:session role:[session role] userActivity:activity errorHandler:errorHandler];
}

- (void)_activateSession:(UISceneSession *)session role:(UISceneSessionRole)requestedRole
            userActivity:(NSUserActivity *)activity errorHandler:(void (^)(NSError *))errorHandler
{
	UIScene *existing = [session scene];
	if (existing != nil) {
		if ([existing isKindOfClass:[UIWindowScene class]]) {
			UIWindowScene *windowScene = (UIWindowScene *)existing;
			[([windowScene keyWindow] ?: [[windowScene windows] firstObject]) makeKeyAndVisible];
		}
		return;
	}
	if (![self supportsMultipleScenes]) {
		report(errorHandler, UISceneErrorCodeMultipleScenesNotSupported);
		return;
	}
	UISceneSessionRole role = requestedRole ?: UIWindowSceneSessionRoleApplication;
	dispatch_async(dispatch_get_main_queue(), ^{
		[self _connectSceneWithRole:role userActivities:activity != nil ? [NSSet setWithObject:activity] : nil
		                URLContexts:nil activate:YES];
	});
}

/* The New Window item of the menu bar. */
- (void)_uikitRequestNewScene:(id)sender
{
	[self requestSceneSessionActivation:nil userActivity:nil options:nil errorHandler:nil];
}

- (void)activateSceneSessionForRequest:(UISceneSessionActivationRequest *)request errorHandler:(void (^)(NSError *))errorHandler
{
	[self _activateSession:[request session] role:[request role] userActivity:[request userActivity]
	          errorHandler:errorHandler];
}

- (void)requestSceneSessionDestruction:(UISceneSession *)session options:(UISceneDestructionRequestOptions *)options
    errorHandler:(void (^)(NSError *))errorHandler
{
	if (session == nil) {
		report(errorHandler, UISceneErrorCodeRequestDenied);
		return;
	}
	dispatch_async(dispatch_get_main_queue(), ^{
		[self _destroySceneSession:session];
	});
}

- (void)requestSceneSessionRefresh:(UISceneSession *)session { }

@end

@implementation UIScene (UISceneRequests)

static const void *const subtitleKey = &subtitleKey;
static const void *const conditionsKey = &conditionsKey;

- (NSString *)subtitle { return objc_getAssociatedObject(self, subtitleKey) ?: @""; }
- (void)setSubtitle:(NSString *)subtitle
{
	objc_setAssociatedObject(self, subtitleKey, subtitle, OBJC_ASSOCIATION_COPY_NONATOMIC);
	if ([self isKindOfClass:[UIWindowScene class]])
		[[(UIWindowScene *)self _hostWindow] setSubtitle:subtitle];
}

- (UISceneActivationConditions *)activationConditions
{
	return associated(self, conditionsKey, ^{ return [[UISceneActivationConditions alloc] init]; });
}

- (void)setActivationConditions:(UISceneActivationConditions *)conditions
{
	objc_setAssociatedObject(self, conditionsKey, conditions, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

- (void)openURL:(NSURL *)url options:(UISceneOpenExternalURLOptions *)options completionHandler:(void (^)(BOOL))completion
{
	[[UIApplication sharedApplication] openURL:url
		options:@{UIApplicationOpenURLOptionUniversalLinksOnly: @([options universalLinksOnly])}
		completionHandler:completion];
}

@end

@implementation UIWindow (UISceneRequests)

static const void *const resizeKey = &resizeKey;

- (BOOL)canResizeToFitContent { return [objc_getAssociatedObject(self, resizeKey) boolValue]; }
- (void)setCanResizeToFitContent:(BOOL)value
{
	objc_setAssociatedObject(self, resizeKey, @(value), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

@end
