#import <UIKit/UIKit.h>
#include <dlfcn.h>
#include <stdio.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

@interface Delegate : NSObject <UIApplicationDelegate> {
    NSMutableArray *_log;
}
@property (nonatomic, readonly) NSMutableArray *log;
@end
@implementation Delegate
@synthesize log = _log;
- (instancetype)init { self = [super init]; _log = [[NSMutableArray alloc] init]; return self; }
- (BOOL)application:(UIApplication *)application willFinishLaunchingWithOptions:(NSDictionary *)options { [_log addObject:@"will"]; return YES; }
- (BOOL)application:(UIApplication *)application didFinishLaunchingWithOptions:(NSDictionary *)options { [_log addObject:@"did"]; return YES; }
@end

/* No event loop is started: the state before launch is Inactive, and the
 * application object is not AppKit's delegate (AppKit's lifecycle reaches UIKit
 * through UIKitMacHelper).  The launch transitions are covered by
 * uikit_application_launch. */
int main(void)
{
    @autoreleasepool {
        if (!dlopen("/System/iOSSupport/System/Library/Frameworks/UIKit.framework/UIKit", RTLD_NOW | RTLD_GLOBAL)) { fprintf(stderr, "dlopen: %s\n", dlerror()); return 2; }
        UIApplication *application = [UIApplication sharedApplication];
        Delegate *delegate = [[Delegate alloc] init];
        application.delegate = delegate;
        CHECK(application.delegate == delegate);

        // Before activation the state is Inactive (observed during launch on macOS 26.7.3 under Mac
        // Catalyst).
        CHECK(application.applicationState == UIApplicationStateInactive);
        CHECK(![application respondsToSelector:@selector(applicationDidFinishLaunching:)]);
        CHECK(delegate.log.count == 0);
        CHECK(application.connectedScenes.count == 0);
        puts("PASS UIKit UIApplication state");
    }
    return 0;
}
