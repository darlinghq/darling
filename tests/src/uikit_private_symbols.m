// CFLAGS: -fobjc-arc -Isrc/frameworks/UIKit/include -F/System/iOSSupport/System/Library/Frameworks -framework Foundation -framework UIKit
/* +[UIImage _systemImageNamed:] and -[UIStatusBarManager setDebugMenuHandler:], which News calls, as they
 * behave on macOS 26.7.3. */
#import <UIKit/UIKit.h>
#include <stdio.h>
#include <stdlib.h>

@interface UIImage (TestSPI)
+ (UIImage *)_systemImageNamed:(NSString *)name;
@end
@interface UIStatusBarManager (TestSPI)
@property (nonatomic, copy) void (^debugMenuHandler)(void);
@end

static int failures;
#define CHECK(condition) do { int ok = !!(condition); printf("%s %s\n", ok ? "PASS" : "FAIL", #condition); failures += !ok; } while (0)

@interface AppDelegate : UIResponder <UIApplicationDelegate>
@end
@implementation AppDelegate
/* Runs before the first window is drawn. */
- (void)checkWithScene:(UIWindowScene *)scene
{
	UIImage *symbol = [UIImage _systemImageNamed:@"star"];
	CHECK(symbol != nil && symbol.isSymbolImage);
	CHECK(CGSizeEqualToSize(symbol.size, [UIImage systemImageNamed:@"star"].size));
	for (NSString *name in @[ @"news", @"newsplus", @"newsplus.fill" ])
		CHECK([UIImage _systemImageNamed:name].isSymbolImage && [UIImage systemImageNamed:name] == nil);
	CHECK([UIImage _systemImageNamed:@"no.such.symbol.name"] == nil);
	CHECK([UIImage _systemImageNamed:@""] == nil && [UIImage _systemImageNamed:nil] == nil);

	UIStatusBarManager *manager = scene.statusBarManager;
	CHECK(manager != nil && scene.statusBarManager == manager);
	CHECK(manager.debugMenuHandler == nil);
	__block int called = 0;
	manager.debugMenuHandler = ^{ called++; };
	CHECK(scene.statusBarManager.debugMenuHandler != nil && called == 0);
	manager.debugMenuHandler = nil;
	CHECK(manager.debugMenuHandler == nil);

	printf("%d failures\n", failures);
	fflush(stdout);
	exit(failures != 0);
}

- (void)sceneWillConnect:(NSNotification *)notification { [self checkWithScene:notification.object]; }

- (BOOL)application:(UIApplication *)application didFinishLaunchingWithOptions:(NSDictionary *)options
{
	UIWindowScene *scene = (UIWindowScene *)application.connectedScenes.anyObject;
	if (scene != nil)
		[self checkWithScene:scene];
	[NSNotificationCenter.defaultCenter addObserver:self selector:@selector(sceneWillConnect:) name:UISceneWillConnectNotification object:nil];
	return YES;
}
@end

int main(int argc, char **argv)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	@autoreleasepool {
		return UIApplicationMain(argc, argv, nil, @"AppDelegate");
	}
}
