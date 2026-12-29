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
#import <UIKit/UIPinchGestureRecognizer.h>
#import <UIKit/UIPanGestureRecognizer.h>
#import <objc/runtime.h>

UISceneSessionRole const UIWindowSceneSessionRoleAssistiveAccessApplication = @"UIWindowSceneSessionRoleAssistiveAccessApplication";
NSNotificationName const UISceneSystemProtectionDidChangeNotification = @"UISceneSystemProtectionDidChangeNotification";

static id associated(id object, const void *key)
{
	return objc_getAssociatedObject(object, key);
}

static void associate(id object, const void *key, id value, objc_AssociationPolicy policy)
{
	objc_setAssociatedObject(object, key, value, policy);
}

static id lazily(id object, const void *key, id (^make)(void))
{
	id value = associated(object, key);
	if (value == nil) {
		value = make();
		associate(object, key, value, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	return value;
}

@implementation UISceneDestructionCondition {
	NSString *_name;
}

- (instancetype)_initWithName:(NSString *)name
{
	if ((self = [super init]))
		_name = [name copy];
	return self;
}

+ (instancetype)userInitiatedDismissal
{
	static UISceneDestructionCondition *condition;
	static dispatch_once_t once;
	dispatch_once(&once, ^{ condition = [[self alloc] _initWithName:@"userInitiatedDismissal"]; });
	return condition;
}

+ (instancetype)systemDisconnection
{
	static UISceneDestructionCondition *condition;
	static dispatch_once_t once;
	dispatch_once(&once, ^{ condition = [[self alloc] _initWithName:@"systemDisconnection"]; });
	return condition;
}

- (id)copyWithZone:(NSZone *)zone { return self; }
- (NSString *)description { return [NSString stringWithFormat:@"<%@: %@>", [self class], _name]; }

@end

static const void *const conditionsKey = &conditionsKey;
static const void *const protectionKey = &protectionKey;
static const void *const extensionKey = &extensionKey;

@interface UISceneSystemProtectionManager ()
- (instancetype)_init;
@end

@implementation UISceneSystemProtectionManager
- (instancetype)_init { return [super init]; }
- (BOOL)isUserAuthenticationEnabled { return NO; }
@end

@implementation UIScene (UIKitSceneAdditions)

- (NSSet<UISceneDestructionCondition *> *)destructionConditions { return associated(self, conditionsKey) ?: [NSSet set]; }
- (void)setDestructionConditions:(NSSet<UISceneDestructionCondition *> *)conditions
{
	associate(self, conditionsKey, conditions, OBJC_ASSOCIATION_COPY_NONATOMIC);
}

- (void)extendStateRestoration
{
	associate(self, extensionKey, @([associated(self, extensionKey) integerValue] + 1), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

- (void)completeStateRestoration
{
	NSInteger count = [associated(self, extensionKey) integerValue];
	if (count > 0)
		associate(self, extensionKey, @(count - 1), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

@end

@implementation UIScene (UIKitSystemProtection)

- (UISceneSystemProtectionManager *)systemProtectionManager
{
	if (![self isKindOfClass:[UIWindowScene class]])
		return nil;
	return lazily(self, protectionKey, ^{ return [[UISceneSystemProtectionManager alloc] _init]; });
}

@end

@implementation UISceneConnectionOptions (UIKitSceneAdditions)
- (UNNotificationResponse *)notificationResponse { return nil; }
- (CKShareMetadata *)cloudKitShareMetadata { return nil; }
@end

@implementation UISceneOpenURLOptions (UIKitSceneAdditions)
- (UIEventAttribution *)eventAttribution { return nil; }
@end

static const void *const attributionKey = &attributionKey;

@implementation UISceneOpenExternalURLOptions (UIKitSceneAdditions)
- (UIEventAttribution *)eventAttribution { return associated(self, attributionKey); }
- (void)setEventAttribution:(UIEventAttribution *)attribution
{
	associate(self, attributionKey, attribution, OBJC_ASSOCIATION_COPY_NONATOMIC);
}
@end

#pragma mark - Windowing

@interface UISceneWindowingBehaviors ()
- (instancetype)_initWithScene:(UIWindowScene *)scene;
- (void)_apply;
@end

@implementation UISceneWindowingBehaviors {
	__weak UIWindowScene *_scene;
	BOOL _closable;
	BOOL _miniaturizable;
}

- (instancetype)_initWithScene:(UIWindowScene *)scene
{
	if ((self = [super init])) {
		_scene = scene;
		_closable = YES;
		_miniaturizable = YES;
	}
	return self;
}

- (void)_apply
{
	[[_scene _hostWindow] setClosable:_closable miniaturizable:_miniaturizable];
}

- (BOOL)isClosable { return _closable; }
- (void)setClosable:(BOOL)closable { _closable = closable; [self _apply]; }
- (BOOL)isMiniaturizable { return _miniaturizable; }
- (void)setMiniaturizable:(BOOL)miniaturizable { _miniaturizable = miniaturizable; [self _apply]; }

@end

@implementation UISceneWindowingControlStyle

static UISceneWindowingControlStyle *windowingStyle(NSUInteger index)
{
	static UISceneWindowingControlStyle *styles[3];
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		for (NSUInteger i = 0; i < 3; i++)
			styles[i] = [[UISceneWindowingControlStyle alloc] _init];
	});
	return styles[index];
}

- (instancetype)_init { return [super init]; }
+ (UISceneWindowingControlStyle *)automaticStyle { return windowingStyle(0); }
+ (UISceneWindowingControlStyle *)unifiedStyle { return windowingStyle(1); }
+ (UISceneWindowingControlStyle *)minimalStyle { return windowingStyle(2); }

@end

static const void *const behaviorsKey = &behaviorsKey;
static const void *const sourceKey = &sourceKey;

@interface UIKitWeakBox : NSObject
@property (nonatomic, weak) id object;
@end
@implementation UIKitWeakBox
@end

@implementation UIWindowScene (UIKitSceneAdditions)

- (UISceneWindowingBehaviors *)windowingBehaviors
{
	return lazily(self, behaviorsKey, ^{ return [[UISceneWindowingBehaviors alloc] _initWithScene:self]; });
}

- (id<UIActivityItemsConfigurationProviding>)activityItemsConfigurationSource
{
	return [(UIKitWeakBox *)associated(self, sourceKey) object];
}

- (void)setActivityItemsConfigurationSource:(id<UIActivityItemsConfigurationProviding>)source
{
	UIKitWeakBox *box = [[UIKitWeakBox alloc] init];
	box.object = source;
	associate(self, sourceKey, box, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

@end

#pragma mark - Placement

@interface UIWindowScenePlacement ()
- (instancetype)_initPlacement;
@end

@implementation UIWindowScenePlacement
- (instancetype)_initPlacement { return [super init]; }
- (id)copyWithZone:(NSZone *)zone { return self; }
@end

@implementation UIWindowSceneStandardPlacement
+ (instancetype)standardPlacement { return [[self alloc] _initPlacement]; }
@end

@implementation UIWindowSceneProminentPlacement
+ (instancetype)prominentPlacement { return [[self alloc] _initPlacement]; }
@end

static const void *const placementKey = &placementKey;

@implementation UIWindowSceneActivationRequestOptions (UIKitPlacement)
- (UIWindowScenePlacement *)placement { return associated(self, placementKey); }
- (void)setPlacement:(UIWindowScenePlacement *)placement
{
	associate(self, placementKey, placement, OBJC_ASSOCIATION_COPY_NONATOMIC);
}
@end

#pragma mark - Activation

@implementation UIWindowSceneActivationConfiguration {
	NSUserActivity *_userActivity;
}

- (instancetype)initWithUserActivity:(NSUserActivity *)userActivity
{
	if ((self = [super init]))
		_userActivity = userActivity;
	return self;
}

- (NSUserActivity *)userActivity { return _userActivity; }

@end

static void activate(UIWindowSceneActivationConfiguration *configuration, void (^errorHandler)(NSError *))
{
	[[UIApplication sharedApplication] requestSceneSessionActivation:nil userActivity:configuration.userActivity
		options:configuration.options errorHandler:errorHandler];
}

static const void *const alternateKey = &alternateKey;
static const void *const providerKey = &providerKey;

@implementation UIWindowSceneActivationAction

@dynamic title;

+ (instancetype)actionWithIdentifier:(UIActionIdentifier)identifier alternateAction:(UIAction *)alternateAction
	configurationProvider:(UIWindowSceneActivationActionConfigurationProvider)configurationProvider
{
	UIWindowSceneActivationActionConfigurationProvider provider = [configurationProvider copy];
	UIWindowSceneActivationAction *action = [self actionWithTitle:@"Open in New Window" image:nil identifier:identifier
		handler:^(__kindof UIAction *performed) {
			if (![[UIApplication sharedApplication] supportsMultipleScenes]) {
				[associated(performed, alternateKey) performWithSender:[performed sender] target:nil];
				return;
			}
			UIWindowSceneActivationConfiguration *configuration = provider((UIWindowSceneActivationAction *)performed);
			if (configuration != nil)
				activate(configuration, nil);
		}];
	associate(action, alternateKey, alternateAction, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	return action;
}

- (void)setTitle:(NSString *)title { [super setTitle:title ?: @"Open in New Window"]; }

@end

@implementation UIWindowSceneActivationInteraction {
	__weak UIView *_view;
	UIWindowSceneActivationInteractionConfigurationProvider _provider;
	void (^_errorHandler)(NSError *);
	UIPinchGestureRecognizer *_pinch;
}

- (instancetype)initWithConfigurationProvider:(UIWindowSceneActivationInteractionConfigurationProvider)provider
	errorHandler:(void (^)(NSError *))errorHandler
{
	if ((self = [super init])) {
		_provider = [provider copy];
		_errorHandler = [errorHandler copy];
	}
	return self;
}

- (UIView *)view { return _view; }

- (void)willMoveToView:(UIView *)view
{
	if (_pinch != nil)
		[_view removeGestureRecognizer:_pinch];
	_pinch = nil;
}

- (void)didMoveToView:(UIView *)view
{
	_view = view;
	if (view == nil)
		return;
	_pinch = [[UIPinchGestureRecognizer alloc] initWithTarget:self action:@selector(_pinched:)];
	[view addGestureRecognizer:_pinch];
}

- (void)_pinched:(UIPinchGestureRecognizer *)pinch
{
	if ([pinch state] != UIGestureRecognizerStateEnded || [pinch scale] <= 1)
		return;
	UIWindowSceneActivationConfiguration *configuration = _provider(self, [pinch locationInView:_view]);
	if (configuration != nil)
		activate(configuration, _errorHandler);
}

@end

@implementation UIWindowSceneDragInteraction {
	__weak UIView *_view;
	UIPanGestureRecognizer *_pan;
}

- (UIView *)view { return _view; }

- (void)willMoveToView:(UIView *)view
{
	if (_pan != nil)
		[_view removeGestureRecognizer:_pan];
	_pan = nil;
}

- (void)didMoveToView:(UIView *)view
{
	_view = view;
	if (view == nil)
		return;
	_pan = [[UIPanGestureRecognizer alloc] initWithTarget:self action:@selector(_panned:)];
	[view addGestureRecognizer:_pan];
}

- (void)_panned:(UIPanGestureRecognizer *)pan
{
	if ([pan state] == UIGestureRecognizerStateBegan)
		[[(UIWindowScene *)[[_view window] windowScene] _hostWindow] performWindowDrag];
}

@end

@implementation UIViewController (UIKitInterfaceOrientation)

- (UIInterfaceOrientation)interfaceOrientation
{
	UIWindowScene *scene = [[[self viewIfLoaded] window] windowScene];
	return scene != nil ? [scene interfaceOrientation] : UIInterfaceOrientationUnknown;
}

@end
