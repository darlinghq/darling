// UIApplication services, scene requests, shortcut items and window scene
// geometry, from the documented contracts and values observed on macOS 27.3
// under Mac Catalyst.  Needs a display.
#import <UIKit/UIKit.h>
#include <stdio.h>
#include <stdlib.h>
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); exit(1); } } while (0)

@interface Delegate : UIResponder <UIApplicationDelegate>
@end

@implementation Delegate {
	BOOL _failedRegistration;
}

- (void)application:(UIApplication *)application didFailToRegisterForRemoteNotificationsWithError:(NSError *)error
{
	CHECK(error != nil);
	_failedRegistration = YES;
}

- (BOOL)application:(UIApplication *)application didFinishLaunchingWithOptions:(NSDictionary *)options
{
	CHECK(UIBackgroundTaskInvalid == 0 && UIMinimumKeepAliveTimeout == 600);
	CHECK([UIApplicationOpenSettingsURLString isEqual:@"app-settings:"]);
	CHECK(![application canOpenURL:[NSURL URLWithString:UIApplicationOpenSettingsURLString]]);
	CHECK(!application.supportsAlternateIcons && application.alternateIconName == nil);

	UIBackgroundTaskIdentifier one = [application beginBackgroundTaskWithExpirationHandler:nil];
	UIBackgroundTaskIdentifier two = [application beginBackgroundTaskWithExpirationHandler:nil];
	CHECK(one != UIBackgroundTaskInvalid && two != one);
	[application endBackgroundTask:one];
	[application endBackgroundTask:two];

	application.applicationIconBadgeNumber = 3;
	CHECK(application.applicationIconBadgeNumber == 3);
	application.applicationIconBadgeNumber = 0;

	UIMutableApplicationShortcutItem *item = [[UIMutableApplicationShortcutItem alloc] initWithType:@"a" localizedTitle:@"A"];
	application.shortcutItems = @[item];
	item.localizedTitle = @"B";
	CHECK([application.shortcutItems.firstObject.localizedTitle isEqual:@"A"]);

	[application beginIgnoringInteractionEvents];
	CHECK(application.isIgnoringInteractionEvents);
	[application endIgnoringInteractionEvents];
	CHECK(!application.isIgnoringInteractionEvents);

	UISceneActivationConditions *conditions = [[UISceneActivationConditions alloc] init];
	CHECK([conditions.canActivateForTargetContentIdentifierPredicate evaluateWithObject:@"x"]);
	CHECK(![conditions.prefersToActivateForTargetContentIdentifierPredicate evaluateWithObject:@"x"]);
	[application registerForRemoteNotifications];

	dispatch_after(dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC), dispatch_get_main_queue(), ^{
		CHECK(self->_failedRegistration);
		UIWindowScene *scene = (UIWindowScene *)application.connectedScenes.anyObject;
		CHECK(scene.titlebar != nil && scene.titlebar == scene.titlebar);
		scene.sizeRestrictions.minimumSize = CGSizeMake(320, 200);
		scene.titlebar.titleVisibility = UITitlebarTitleVisibilityHidden;
		UIWindow *window = [[UIWindow alloc] initWithWindowScene:scene];
		[window makeKeyAndVisible];
		CHECK(application.keyWindow == window);
		CHECK(scene.statusBarManager.statusBarHidden);
		CHECK(scene.effectiveGeometry.systemFrame.size.width > 0);
		CHECK(scene.effectiveGeometry.minimumSize.width == 320);
		__block BOOL refused = NO;
		[application requestSceneSessionActivation:nil userActivity:nil options:nil errorHandler:^(NSError *error) {
			CHECK([error.domain isEqual:UISceneErrorDomain] && error.code == UISceneErrorCodeMultipleScenesNotSupported);
			refused = YES;
		}];
		dispatch_after(dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC), dispatch_get_main_queue(), ^{
			CHECK(refused);
			puts("PASS UIKit app services: application");
			exit(0);
		});
	});
	return YES;
}

@end

int main(int argc, char *argv[])
{
	@autoreleasepool {
		return UIApplicationMain(argc, argv, nil, @"Delegate");
	}
}
