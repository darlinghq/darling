/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * A scene-based launch: with a UIApplicationSceneManifest in the Info.plist, UIApplicationMain calls
 * didFinishLaunching, connects one UIWindowScene with the configured delegate class, and the scene
 * delegate receives willConnect, willEnterForeground and didBecomeActive in that order while the
 * application delegate's activation methods are not called (Apple's public UISceneDelegate and
 * UIApplicationDelegate documentation).  Needs a display.
 *
 * Build with the Info.plist embedded in the executable:
 *   -sectcreate __TEXT __info_plist uikit_scene_lifecycle.plist
 */
#import <UIKit/UIKit.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>

static NSMutableArray<NSString *> *sLog;

@interface SceneTestAppDelegate : UIResponder <UIApplicationDelegate>
@end
@implementation SceneTestAppDelegate
- (BOOL)application:(UIApplication *)application didFinishLaunchingWithOptions:(NSDictionary *)options
{
    [sLog addObject:@"app-did-finish"];
    return YES;
}
- (void)applicationDidBecomeActive:(UIApplication *)application
{
    [sLog addObject:@"app-did-become-active"];
}
@end

@interface SceneTestDelegate : UIResponder <UIWindowSceneDelegate>
@property (nonatomic, strong) UIWindow *window;
@end
@implementation SceneTestDelegate
- (void)scene:(UIScene *)scene willConnectToSession:(UISceneSession *)session options:(UISceneConnectionOptions *)options
{
    [sLog addObject:@"will-connect"];
    if (![scene isKindOfClass:[UIWindowScene class]] || session.role != UIWindowSceneSessionRoleApplication
        || ![session.configuration.name isEqualToString:@"Default Configuration"])
        [sLog addObject:@"bad-scene"];
    self.window = [[UIWindow alloc] initWithWindowScene:(UIWindowScene *)scene];
    self.window.rootViewController = [[UIViewController alloc] init];
    [self.window makeKeyAndVisible];
}
- (void)sceneWillEnterForeground:(UIScene *)scene { [sLog addObject:@"will-enter-foreground"]; }
- (void)sceneDidBecomeActive:(UIScene *)scene
{
    [sLog addObject:@"did-become-active"];
    [self performSelector:@selector(check) withObject:nil afterDelay:0.5];
}
- (void)check
{
    NSArray *expected = @[@"app-did-finish", @"will-connect", @"will-enter-foreground", @"did-become-active"];
    UIApplication *app = [UIApplication sharedApplication];
    UIWindowScene *scene = (UIWindowScene *)[app.connectedScenes anyObject];
    BOOL ok = [sLog isEqualToArray:expected] && app.connectedScenes.count == 1
              && scene.activationState == UISceneActivationStateForegroundActive
              && scene.keyWindow == self.window && [app.windows containsObject:self.window]
              && self.window.windowScene == scene && self.window.nextResponder == scene;
    if (ok)
        puts("PASS UIKit scene lifecycle");
    else
        fprintf(stderr, "FAIL log %s\n", [[sLog description] UTF8String]);
    exit(ok ? 0 : 1);
}
@end

int main(int argc, char *argv[])
{
    if (!dlopen("/System/iOSSupport/System/Library/Frameworks/UIKit.framework/UIKit", RTLD_NOW | RTLD_GLOBAL)) {
        fprintf(stderr, "dlopen: %s\n", dlerror());
        return 2;
    }
    sLog = [[NSMutableArray alloc] init];
    @autoreleasepool {
        UIApplicationMain(argc, argv, nil, @"SceneTestAppDelegate");
    }
    return 1;
}
