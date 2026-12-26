#import <UIKit/UIKit.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>

/* Runs UIApplicationMain: the delegate sees willFinishLaunching before didFinishLaunching with the
 * application Inactive, and the application becomes Active once AppKit reports activation. The test
 * waits for applicationDidBecomeActive:, up to a limit. */

static NSMutableArray *sLog;
static UIApplicationState sStateAtWill = -99, sStateAtDid = -99;

@interface LaunchDelegate : NSObject <UIApplicationDelegate>
@end
@implementation LaunchDelegate
- (BOOL)application:(UIApplication *)application willFinishLaunchingWithOptions:(NSDictionary *)options
{
    [sLog addObject:@"will"];
    sStateAtWill = application.applicationState;
    return YES;
}
- (BOOL)application:(UIApplication *)application didFinishLaunchingWithOptions:(NSDictionary *)options
{
    [sLog addObject:@"did"];
    sStateAtDid = application.applicationState;
    [self performSelector:@selector(check) withObject:nil afterDelay:60];
    return YES;
}
- (void)applicationDidBecomeActive:(UIApplication *)application
{
    [self performSelector:@selector(check) withObject:nil afterDelay:0];
}
/* Runs after activation, or when the limit passes without it. */
- (void)check
{
    BOOL ok = [sLog isEqualToArray:@[@"will", @"did"]] &&
              sStateAtWill == UIApplicationStateInactive && sStateAtDid == UIApplicationStateInactive &&
              [UIApplication sharedApplication].applicationState == UIApplicationStateActive;
    if (!ok)
        fprintf(stderr, "FAIL log %s will %ld did %ld now %ld\n", [[sLog description] UTF8String],
                (long)sStateAtWill, (long)sStateAtDid, (long)[UIApplication sharedApplication].applicationState);
    else
        puts("PASS UIKit application launch order and state");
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
        return UIApplicationMain(argc, argv, nil, @"LaunchDelegate");
    }
}
