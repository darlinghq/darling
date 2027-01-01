#import <UIKit/UIKit.h>
#include <dlfcn.h>
#include <stdio.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

/* Needs a display: a visible window scene opens a native window. */
/* Runs the main run loop for up to three seconds until the window reports being key. */
static BOOL WaitUntilKey(UIWindow *window)
{
    NSDate *deadline = [NSDate dateWithTimeIntervalSinceNow:3];
    while (!window.keyWindow && [deadline timeIntervalSinceNow] > 0)
        [[NSRunLoop currentRunLoop] runMode:NSDefaultRunLoopMode beforeDate:[NSDate dateWithTimeIntervalSinceNow:0.05]];
    return window.keyWindow;
}

int main(void)
{
    @autoreleasepool {
        if (!dlopen("/System/iOSSupport/System/Library/Frameworks/UIKit.framework/UIKit", RTLD_NOW | RTLD_GLOBAL)) { fprintf(stderr, "dlopen: %s\n", dlerror()); return 2; }
        Class sceneClass = NSClassFromString(@"UIWindowScene");
        CHECK(sceneClass != Nil);
        CHECK([sceneClass instancesRespondToSelector:@selector(screen)]);

        // Scenes are normally made by UIApplication; the test makes them without a session.
        UIWindowScene *scene = [[sceneClass alloc] initWithSession:(id)nil connectionOptions:(id)nil];
        UIWindowScene *other = [[sceneClass alloc] initWithSession:(id)nil connectionOptions:(id)nil];
        CHECK(scene.windows.count == 0 && scene.keyWindow == nil);

        UIWindow *first = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 100, 100)];
        UIWindow *second = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 50, 50)];
        CHECK(first.windowScene == nil);
        first.windowScene = scene;
        second.windowScene = scene;
        NSArray *both = @[first, second];
        CHECK([scene.windows isEqualToArray:both]);
        CHECK(first.windowScene == scene);

        // Setting the same scene again does not duplicate; moving a window leaves the old scene.
        first.windowScene = scene;
        CHECK(scene.windows.count == 2);
        second.windowScene = other;
        NSArray *inScene = @[first], *inOther = @[second];
        CHECK([scene.windows isEqualToArray:inScene] && [other.windows isEqualToArray:inOther]);
        first.windowScene = nil;
        CHECK(scene.windows.count == 0 && first.windowScene == nil);

        // A window that is not key is not the scene's keyWindow.
        CHECK(!first.keyWindow);
        CHECK(scene.keyWindow == nil);
        // A window made key and visible is its scene's keyWindow, and stops being it when another takes
        // over.
        UIWindow *keyed = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 120, 80)];
        keyed.windowScene = scene;
        UIWindow *later = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 120, 80)];
        later.windowScene = scene;
        [keyed makeKeyAndVisible];
        CHECK(WaitUntilKey(keyed));
        CHECK(scene.keyWindow == keyed);
        CHECK(!later.keyWindow);
        [later makeKeyAndVisible];
        CHECK(WaitUntilKey(later));
        CHECK(scene.keyWindow == later && !keyed.keyWindow);
        CHECK(scene.windows.count == 2);

        puts("PASS UIKit UIWindowScene");
    }
    return 0;
}
