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
#import <UIFoundation/UIFoundationGraphicsContext.h>
#import "UIApplicationStoryboard.h"
#import "UIKitPrivate.h"
#import <objc/message.h>

NSNotificationName const UIApplicationDidFinishLaunchingNotification = @"UIApplicationDidFinishLaunchingNotification";
NSNotificationName const UIApplicationDidBecomeActiveNotification = @"UIApplicationDidBecomeActiveNotification";
NSNotificationName const UIApplicationWillResignActiveNotification = @"UIApplicationWillResignActiveNotification";
NSNotificationName const UIApplicationDidEnterBackgroundNotification = @"UIApplicationDidEnterBackgroundNotification";
NSNotificationName const UIApplicationWillEnterForegroundNotification = @"UIApplicationWillEnterForegroundNotification";
NSNotificationName const UIApplicationWillTerminateNotification = @"UIApplicationWillTerminateNotification";
NSNotificationName const UIApplicationDidReceiveMemoryWarningNotification = @"UIApplicationDidReceiveMemoryWarningNotification";
NSNotificationName const UIApplicationSignificantTimeChangeNotification = @"UIApplicationSignificantTimeChangeNotification";
NSNotificationName const UIApplicationBackgroundRefreshStatusDidChangeNotification = @"UIApplicationBackgroundRefreshStatusDidChangeNotification";
NSNotificationName const UIApplicationUserDidTakeScreenshotNotification = @"UIApplicationUserDidTakeScreenshotNotification";
NSNotificationName const UIApplicationProtectedDataWillBecomeUnavailable = @"UIApplicationProtectedDataWillBecomeUnavailable";
NSNotificationName const UIApplicationProtectedDataDidBecomeAvailable = @"UIApplicationProtectedDataDidBecomeAvailable";
UIApplicationLaunchOptionsKey const UIApplicationLaunchOptionsURLKey = @"UIApplicationLaunchOptionsURLKey";
UIApplicationLaunchOptionsKey const UIApplicationLaunchOptionsSourceApplicationKey = @"UIApplicationLaunchOptionsSourceApplicationKey";
UIApplicationLaunchOptionsKey const UIApplicationLaunchOptionsAnnotationKey = @"UIApplicationLaunchOptionsAnnotationKey";
UIApplicationLaunchOptionsKey const UIApplicationLaunchOptionsRemoteNotificationKey = @"UIApplicationLaunchOptionsRemoteNotificationKey";
UIApplicationLaunchOptionsKey const UIApplicationLaunchOptionsLocationKey = @"UIApplicationLaunchOptionsLocationKey";
UIApplicationLaunchOptionsKey const UIApplicationLaunchOptionsNewsstandDownloadsKey = @"UIApplicationLaunchOptionsNewsstandDownloadsKey";
UIApplicationLaunchOptionsKey const UIApplicationLaunchOptionsBluetoothCentralsKey = @"UIApplicationLaunchOptionsBluetoothCentralsKey";
UIApplicationLaunchOptionsKey const UIApplicationLaunchOptionsBluetoothPeripheralsKey = @"UIApplicationLaunchOptionsBluetoothPeripheralsKey";
UIApplicationLaunchOptionsKey const UIApplicationLaunchOptionsShortcutItemKey = @"UIApplicationLaunchOptionsShortcutItemKey";
UIApplicationLaunchOptionsKey const UIApplicationLaunchOptionsUserActivityTypeKey = @"UIApplicationLaunchOptionsUserActivityTypeKey";
UIApplicationLaunchOptionsKey const UIApplicationLaunchOptionsCloudKitShareMetadataKey = @"UIApplicationLaunchOptionsCloudKitShareMetadataKey";
UIApplicationOpenURLOptionsKey const UIApplicationOpenURLOptionsSourceApplicationKey = @"UIApplicationOpenURLOptionsSourceApplicationKey";
UIApplicationOpenURLOptionsKey const UIApplicationOpenURLOptionsAnnotationKey = @"UIApplicationOpenURLOptionsAnnotationKey";
UIApplicationOpenURLOptionsKey const UIApplicationOpenURLOptionsOpenInPlaceKey = @"UIApplicationOpenURLOptionsOpenInPlaceKey";
UIApplicationOpenURLOptionsKey const UIApplicationOpenURLOptionsEventAttributionKey = @"UIApplicationOpenURLOptionsEventAttributionKey";
UIApplicationOpenExternalURLOptionsKey const UIApplicationOpenURLOptionUniversalLinksOnly = @"UIApplicationOpenURLOptionUniversalLinksOnly";
// The two settings URL strings were read from a Mac Catalyst process on macOS 27.3.
NSString *const UIApplicationOpenSettingsURLString = @"app-settings:";
NSString *const UIApplicationOpenNotificationSettingsURLString = @"app-settings:notifications";

// Applications bind this name to read the shared application without creating it.
UIApplication *UIApp;

@interface UIApplication ()
- (void)_willFinishLaunching;
- (void)_didFinishLaunching;
- (void)_didBecomeActive;
- (void)_willResignActive;
- (void)_didEnterBackground;
- (void)_willTerminate;
- (void)_setOwnedDelegate:(id<UIApplicationDelegate>)delegate;
@end

/* Receives the native lifecycle from UIKitMacHelper and drives the UIKit one. */
@interface UIApplicationLifecycle : NSObject <UIMHApplicationClient>
@end

@implementation UIApplication {
	__weak id<UIApplicationDelegate> _delegate;
	id<UIApplicationDelegate> _ownedDelegate;
	UIApplicationState _applicationState;
	NSMutableSet<UIScene *> *_connectedScenes;
	NSMutableSet<UISceneSession *> *_openSessions;
	UIWindowScene *_defaultWindowScene;
	BOOL _idleTimerDisabled;
	BOOL _launching;
	NSMutableArray<NSURL *> *_pendingURLs;
	NSInteger _ignoringCount;
}

+ (UIApplication *)sharedApplication
{
	if (UIApp == nil)
		UIApp = [[UIApplication alloc] init];
	return UIApp;
}

/* Private method queried during window setup; Darling does not snapshot a
 * launch-screen default PNG.  GUESS: returns NO (not yet measured on macOS). */
+ (BOOL)shouldMakeUIForDefaultPNG
{
	return NO;
}

- (instancetype)init
{
	if ((self = [super init])) {
		_applicationState = UIApplicationStateInactive;
		_connectedScenes = [[NSMutableSet alloc] init];
		_openSessions = [[NSMutableSet alloc] init];
		if (UIApp == nil)
			UIApp = self;
	}
	return self;
}

- (id<UIApplicationDelegate>)delegate
{
	return _delegate;
}

/* UIApplication does not retain its delegate. */
- (void)setDelegate:(id<UIApplicationDelegate>)delegate
{
	_delegate = delegate;
}

- (UIApplicationState)applicationState { return _applicationState; }
- (NSSet<UIScene *> *)connectedScenes { return [_connectedScenes copy]; }
- (NSSet<UISceneSession *> *)openSessions { return [_openSessions copy]; }
- (BOOL)isIdleTimerDisabled { return _idleTimerDisabled; }
- (void)setIdleTimerDisabled:(BOOL)value { _idleTimerDisabled = value; }
- (BOOL)isIgnoringInteractionEvents { return _ignoringCount > 0; }
- (void)beginIgnoringInteractionEvents { _ignoringCount++; }
- (void)endIgnoringInteractionEvents
{
	if (_ignoringCount > 0)
		_ignoringCount--;
}

/* UIApplicationSupportsMultipleScenes in the scene manifest. */
- (BOOL)supportsMultipleScenes
{
	NSDictionary *manifest = [[NSBundle mainBundle] objectForInfoDictionaryKey:@"UIApplicationSceneManifest"];
	return [manifest isKindOfClass:[NSDictionary class]]
	       && [[manifest objectForKey:@"UIApplicationSupportsMultipleScenes"] boolValue];
}

- (NSArray<UIWindow *> *)windows
{
	NSMutableArray *windows = [NSMutableArray array];
	for (UIScene *scene in _connectedScenes)
		if ([scene isKindOfClass:[UIWindowScene class]])
			[windows addObjectsFromArray:[(UIWindowScene *)scene windows]];
	return windows;
}

- (UIWindowScene *)_defaultWindowScene
{
	return _defaultWindowScene;
}

/* The application's next responder is its delegate when that is a plain
 * UIResponder (not a view, view controller or the application itself). */
- (UIResponder *)nextResponder
{
	id delegate = _delegate;
	if ([delegate isKindOfClass:[UIResponder class]] && ![delegate isKindOfClass:[UIView class]]
	    && ![delegate isKindOfClass:[UIViewController class]] && ![delegate isKindOfClass:[UIApplication class]])
		return delegate;
	return nil;
}

- (void)sendEvent:(UIEvent *)event
{
	if (_ignoringCount > 0)
		return;
	if ([event type] == UIEventTypeTouches) {
		NSMutableArray<UIWindow *> *windows = [NSMutableArray array];
		for (UITouch *touch in [event allTouches])
			if ([touch window] != nil && ![windows containsObject:[touch window]])
				[windows addObject:[touch window]];
		for (UIWindow *window in windows)
			[window sendEvent:event];
	} else if ([event type] == UIEventTypePresses) {
		UIPress *press = [[(UIPressesEvent *)event allPresses] anyObject];
		[[press window] sendEvent:event];
	}
}

/* A nil target starts at the first responder, or at the sender when there is
 * none, and walks the responder chain. */
- (BOOL)sendAction:(SEL)action to:(id)target from:(id)sender forEvent:(UIEvent *)event
{
	if (action == NULL)
		return NO;
	id receiver = target;
	if (receiver == nil) {
		UIResponder *start = _UIKitCurrentFirstResponder();
		if (start == nil && [sender isKindOfClass:[UIResponder class]])
			start = sender;
		receiver = [start targetForAction:action withSender:sender];
	}
	if (receiver == nil || ![receiver respondsToSelector:action])
		return NO;
	((void (*)(id, SEL, id, id))objc_msgSend)(receiver, action, sender, event);
	return YES;
}

#pragma mark - Scenes

static NSDictionary *sceneManifest(void)
{
	NSDictionary *manifest = [[NSBundle mainBundle] objectForInfoDictionaryKey:@"UIApplicationSceneManifest"];
	return [manifest isKindOfClass:[NSDictionary class]] ? manifest : nil;
}

/* The Info.plist configurations of a role. */
static NSArray<NSDictionary *> *manifestConfigurations(UISceneSessionRole role)
{
	NSDictionary *configurations = [sceneManifest() objectForKey:@"UISceneConfigurations"];
	if (![configurations isKindOfClass:[NSDictionary class]])
		return @[];
	NSArray *list = [configurations objectForKey:role];
	return [list isKindOfClass:[NSArray class]] ? list : @[];
}

static UISceneConfiguration *configurationFromEntry(NSDictionary *entry, UISceneSessionRole role)
{
	if (![entry isKindOfClass:[NSDictionary class]])
		return nil;
	UISceneConfiguration *configuration =
		[UISceneConfiguration configurationWithName:[entry objectForKey:@"UISceneConfigurationName"] sessionRole:role];
	NSString *sceneClass = [entry objectForKey:@"UISceneClassName"];
	NSString *delegateClass = [entry objectForKey:@"UISceneDelegateClassName"];
	if ([sceneClass isKindOfClass:[NSString class]])
		configuration.sceneClass = NSClassFromString(sceneClass);
	if ([delegateClass isKindOfClass:[NSString class]])
		configuration.delegateClass = NSClassFromString(delegateClass);
	configuration.storyboard = UISceneStoryboardForManifestEntry(entry);
	return configuration;
}

/* A configuration the delegate returns by name takes its classes from the
 * Info.plist entry of the same name. */
static UISceneConfiguration *completeConfiguration(UISceneConfiguration *configuration)
{
	if (configuration.sceneClass != Nil || configuration.delegateClass != Nil || configuration.name == nil)
		return configuration;
	for (NSDictionary *entry in manifestConfigurations(configuration.role)) {
		if ([[entry objectForKey:@"UISceneConfigurationName"] isEqual:configuration.name])
			return configurationFromEntry(entry, configuration.role) ?: configuration;
	}
	return configuration;
}

- (UIScene *)_connectSceneWithRole:(UISceneSessionRole)role
{
	return [self _connectSceneWithRole:role userActivities:nil URLContexts:nil activate:NO];
}

- (UIScene *)_connectSceneWithRole:(UISceneSessionRole)role userActivities:(NSSet *)activities
                       URLContexts:(NSSet *)contexts activate:(BOOL)activate
{
	UISceneConnectionOptions *options = [[UISceneConnectionOptions alloc] _initEmpty];
	[options _setURLContexts:contexts userActivities:activities];
	UISceneConfiguration *configuration = configurationFromEntry([manifestConfigurations(role) firstObject], role)
	                                      ?: [UISceneConfiguration configurationWithName:nil sessionRole:role];
	UISceneSession *session = [[UISceneSession alloc] _initWithRole:role configuration:configuration];
	_UIKitRestoreSceneSession(session);
	id<UIApplicationDelegate> delegate = _delegate;
	if ([delegate respondsToSelector:@selector(application:configurationForConnectingSceneSession:options:)]) {
		UISceneConfiguration *chosen = [delegate application:self configurationForConnectingSceneSession:session
		                                              options:options];
		if (chosen != nil) {
			configuration = completeConfiguration(chosen);
			UISceneSession *chosenSession = [[UISceneSession alloc] _initWithRole:role configuration:configuration];
			[chosenSession setValue:session.persistentIdentifier forKey:@"persistentIdentifier"];
			chosenSession.stateRestorationActivity = session.stateRestorationActivity;
			session = chosenSession;
		}
	}
	Class sceneClass = configuration.sceneClass ?: [UIWindowScene class];
	UIScene *scene = [[sceneClass alloc] initWithSession:session connectionOptions:options];
	Class delegateClass = configuration.delegateClass;
	if (delegateClass != Nil)
		scene.delegate = [[delegateClass alloc] init];
	[_openSessions addObject:session];
	[_connectedScenes addObject:scene];
	UIWindow *storyboardWindow = UISceneInstallStoryboard(scene, configuration);
	[[NSNotificationCenter defaultCenter] postNotificationName:UISceneWillConnectNotification object:scene];
	id<UISceneDelegate> sceneDelegate = scene.delegate;
	if ([sceneDelegate respondsToSelector:@selector(scene:willConnectToSession:options:)])
		[sceneDelegate scene:scene willConnectToSession:session options:options];
	if (storyboardWindow != nil && ![storyboardWindow isKeyWindow])
		[storyboardWindow makeKeyAndVisible];
	if (session.stateRestorationActivity != nil
	    && [sceneDelegate respondsToSelector:@selector(scene:restoreInteractionStateWithUserActivity:)])
		[sceneDelegate scene:scene restoreInteractionStateWithUserActivity:session.stateRestorationActivity];
	if (activate)
		[scene _setActivationState:_applicationState == UIApplicationStateActive
			? UISceneActivationStateForegroundActive : UISceneActivationStateForegroundInactive];
	return scene;
}

/* Hides the scene's windows, closes its native window, tells the delegates and
 * forgets the session. */
- (void)_destroySceneSession:(UISceneSession *)session
{
	UIScene *scene = [session scene];
	id<UIApplicationDelegate> delegate = _delegate;
	if (scene != nil) {
		[scene _setActivationState:UISceneActivationStateBackground];
		if ([scene isKindOfClass:[UIWindowScene class]]) {
			UIWindowScene *windowScene = (UIWindowScene *)scene;
			for (UIWindow *window in [windowScene windows])
				[window setHidden:YES];
			[[windowScene _hostWindow] setClient:nil];
			[[windowScene _hostWindow] close];
		}
		/* QUIRK: the application delegate hears of the discarded session
		 * before the scene disconnects.  Not documented.  Evidence: black-box
		 * observation on macOS 26.7.3 (tier 2).
		 * Test: tests/src/uikit_scene_sessions.m */
		[_openSessions removeObject:session];
		if ([delegate respondsToSelector:@selector(application:didDiscardSceneSessions:)])
			[delegate application:self didDiscardSceneSessions:[NSSet setWithObject:session]];
		[scene _setActivationState:UISceneActivationStateUnattached];
		if ([[scene delegate] respondsToSelector:@selector(sceneDidDisconnect:)])
			[[scene delegate] sceneDidDisconnect:scene];
		[[NSNotificationCenter defaultCenter] postNotificationName:UISceneDidDisconnectNotification object:scene];
		[_connectedScenes removeObject:scene];
	} else {
		[_openSessions removeObject:session];
		if ([delegate respondsToSelector:@selector(application:didDiscardSceneSessions:)])
			[delegate application:self didDiscardSceneSessions:[NSSet setWithObject:session]];
	}
}

#pragma mark - Opened URLs

/* URLs that arrive during launch are kept for the first scene (or the
 * application delegate); later ones go to the key scene. */
- (void)_openURLs:(NSArray<NSURL *> *)urls
{
	if (_launching || [_connectedScenes count] == 0) {
		if (_pendingURLs == nil)
			_pendingURLs = [NSMutableArray array];
		[_pendingURLs addObjectsFromArray:urls];
		return;
	}
	id<UIApplicationDelegate> delegate = _delegate;
	UIScene *scene = [[[self keyWindow] windowScene] ?: [_connectedScenes anyObject] self];
	id<UISceneDelegate> sceneDelegate = [scene delegate];
	if ([self _usesScenes] && [sceneDelegate respondsToSelector:@selector(scene:openURLContexts:)]) {
		NSMutableSet *contexts = [NSMutableSet set];
		for (NSURL *url in urls)
			[contexts addObject:[[UIOpenURLContext alloc] _initWithURL:url]];
		[sceneDelegate scene:scene openURLContexts:contexts];
	} else if ([delegate respondsToSelector:@selector(application:openURL:options:)]) {
		for (NSURL *url in urls)
			[delegate application:self openURL:url options:@{}];
	}
}

- (void)_sceneDidConnect:(UIScene *)scene
{
	[_connectedScenes addObject:scene];
}

#pragma mark - Lifecycle

- (BOOL)_usesScenes
{
	return sceneManifest() != nil;
}

- (void)_willFinishLaunching
{
	id<UIApplicationDelegate> delegate = _delegate;
	/* An application without a scene manifest gets one window scene before its
	 * delegate runs, so the windows it creates have a scene to appear in. */
	if (![self _usesScenes] && _defaultWindowScene == nil) {
		UISceneConfiguration *configuration = [UISceneConfiguration configurationWithName:nil
		                                                                      sessionRole:UIWindowSceneSessionRoleApplication];
		UISceneSession *session = [[UISceneSession alloc] _initWithRole:UIWindowSceneSessionRoleApplication
		                                                  configuration:configuration];
		_defaultWindowScene = [[UIWindowScene alloc] initWithSession:session
		                                           connectionOptions:[[UISceneConnectionOptions alloc] _initEmpty]];
		[_openSessions addObject:session];
		[_connectedScenes addObject:_defaultWindowScene];
	}
	/* A main nib can connect the application's delegate. */
	UIApplicationLoadMainInterface(self);
	delegate = _delegate;
	if ([delegate respondsToSelector:@selector(application:willFinishLaunchingWithOptions:)])
		[delegate application:self willFinishLaunchingWithOptions:nil];
}

- (void)_didFinishLaunching
{
	id<UIApplicationDelegate> delegate = _delegate;
	/* Showing a window can activate the native application before this
	 * method is done; activation is reported after the launch callbacks and
	 * scene connection. */
	_launching = YES;
	NSArray<NSURL *> *urls = [_pendingURLs copy];
	_pendingURLs = nil;
	NSDictionary *launchOptions = [urls count] > 0 ? @{UIApplicationLaunchOptionsURLKey: [urls firstObject]} : nil;
	if (![self _usesScenes])
		_UIKitRestoreApplicationState();
	if ([delegate respondsToSelector:@selector(application:didFinishLaunchingWithOptions:)])
		[delegate application:self didFinishLaunchingWithOptions:launchOptions];
	else if ([delegate respondsToSelector:@selector(applicationDidFinishLaunching:)])
		[delegate applicationDidFinishLaunching:self];
	UIApplicationShowMainInterface(self);
	[[NSNotificationCenter defaultCenter] postNotificationName:UIApplicationDidFinishLaunchingNotification object:self];
	if ([self _usesScenes]) {
		NSMutableSet *contexts = [NSMutableSet set];
		for (NSURL *url in urls)
			[contexts addObject:[[UIOpenURLContext alloc] _initWithURL:url]];
		[self _connectSceneWithRole:UIWindowSceneSessionRoleApplication userActivities:nil URLContexts:contexts
		                   activate:NO];
		/* The other windows that were open. */
		while ([self supportsMultipleScenes] && _UIKitPendingSceneCount(UIWindowSceneSessionRoleApplication) > 0)
			[self _connectSceneWithRole:UIWindowSceneSessionRoleApplication userActivities:nil URLContexts:nil
			                   activate:NO];
	}
	for (UIScene *scene in [_connectedScenes copy])
		[scene _setActivationState:UISceneActivationStateForegroundInactive];
	_launching = NO;
	if (![self _usesScenes] && [urls count] > 0)
		[self _openURLs:urls];
	if ([_pendingURLs count] > 0) {
		NSArray<NSURL *> *late = [_pendingURLs copy];
		_pendingURLs = nil;
		[self _openURLs:late];
	}
	if ([UIMHApplication isActive])
		[self _didBecomeActive];
}

/* With a scene manifest the scene delegates receive the activation changes and
 * the application delegate's methods for them are not called. */
- (void)_didBecomeActive
{
	if (_launching || _applicationState == UIApplicationStateActive)
		return;
	BOOL wasBackground = _applicationState == UIApplicationStateBackground;
	id<UIApplicationDelegate> delegate = _delegate;
	BOOL scenes = [self _usesScenes];
	if (wasBackground) {
		if (!scenes && [delegate respondsToSelector:@selector(applicationWillEnterForeground:)])
			[delegate applicationWillEnterForeground:self];
		[[NSNotificationCenter defaultCenter] postNotificationName:UIApplicationWillEnterForegroundNotification object:self];
	}
	_applicationState = UIApplicationStateActive;
	for (UIScene *scene in [_connectedScenes copy])
		[scene _setActivationState:UISceneActivationStateForegroundActive];
	if (!scenes && [delegate respondsToSelector:@selector(applicationDidBecomeActive:)])
		[delegate applicationDidBecomeActive:self];
	[[NSNotificationCenter defaultCenter] postNotificationName:UIApplicationDidBecomeActiveNotification object:self];
}

- (void)_willResignActive
{
	if (_applicationState != UIApplicationStateActive)
		return;
	id<UIApplicationDelegate> delegate = _delegate;
	if (![self _usesScenes] && [delegate respondsToSelector:@selector(applicationWillResignActive:)])
		[delegate applicationWillResignActive:self];
	[[NSNotificationCenter defaultCenter] postNotificationName:UIApplicationWillResignActiveNotification object:self];
	for (UIScene *scene in [_connectedScenes copy])
		[scene _setActivationState:UISceneActivationStateForegroundInactive];
	_applicationState = UIApplicationStateInactive;
}

- (void)_didEnterBackground
{
	[self _willResignActive];
	if (_applicationState == UIApplicationStateBackground)
		return;
	_applicationState = UIApplicationStateBackground;
	_UIKitSaveState([self _usesScenes]);
	for (UIScene *scene in [_connectedScenes copy])
		[scene _setActivationState:UISceneActivationStateBackground];
	id<UIApplicationDelegate> delegate = _delegate;
	if (![self _usesScenes] && [delegate respondsToSelector:@selector(applicationDidEnterBackground:)])
		[delegate applicationDidEnterBackground:self];
	[[NSNotificationCenter defaultCenter] postNotificationName:UIApplicationDidEnterBackgroundNotification object:self];
}

- (void)_willTerminate
{
	_UIKitSaveState([self _usesScenes]);
	id<UIApplicationDelegate> delegate = _delegate;
	if ([delegate respondsToSelector:@selector(applicationWillTerminate:)])
		[delegate applicationWillTerminate:self];
	[[NSNotificationCenter defaultCenter] postNotificationName:UIApplicationWillTerminateNotification object:self];
}

- (void)_setOwnedDelegate:(id<UIApplicationDelegate>)delegate
{
	_ownedDelegate = delegate;
	_delegate = delegate;
}

@end

@implementation UIApplicationLifecycle

- (void)applicationOpenURLs:(NSArray<NSURL *> *)urls { [[UIApplication sharedApplication] _openURLs:urls]; }

- (void)applicationWillFinishLaunching { [[UIApplication sharedApplication] _willFinishLaunching]; }
- (void)applicationDidFinishLaunching { [[UIApplication sharedApplication] _didFinishLaunching]; }
- (void)applicationDidBecomeActive { [[UIApplication sharedApplication] _didBecomeActive]; }
- (void)applicationWillResignActive { [[UIApplication sharedApplication] _willResignActive]; }
/* A hidden Mac application is treated as being in the background. */
- (void)applicationDidHide { [[UIApplication sharedApplication] _didEnterBackground]; }
- (void)applicationWillUnhide { }
- (void)applicationWillTerminate { [[UIApplication sharedApplication] _willTerminate]; }

- (void)applicationShouldReopen
{
	for (UIWindow *window in [[UIApplication sharedApplication] windows])
		if ([window isKeyWindow])
			[window makeKeyAndVisible];
}

@end

/* The application object is an instance of principalClassName (UIApplication
 * when nil) and the delegate an instance of delegateClassName.  Never
 * returns. */
// UITextAttachmentCell.m
@interface _UITextAttachmentCell : NSObject
@end

int UIApplicationMain(int argc, char *argv[], NSString *principalClassName, NSString *delegateClassName)
{
	@autoreleasepool {
		_UIFoundationSetTextAttachmentCellClass([_UITextAttachmentCell class]);
		Class applicationClass = principalClassName != nil ? NSClassFromString(principalClassName) : Nil;
		if (applicationClass == Nil || ![applicationClass isSubclassOfClass:[UIApplication class]])
			applicationClass = [UIApplication class];
		if (UIApp == nil)
			UIApp = [[applicationClass alloc] init];
		UIApplication *application = UIApp;

		if (delegateClassName != nil) {
			Class delegateClass = NSClassFromString(delegateClassName);
			if (delegateClass != Nil)
				[application _setOwnedDelegate:[[delegateClass alloc] init]];
		}

		[UIMHApplication runWithClient:[[UIApplicationLifecycle alloc] init]];
	}
	exit(0);
}
