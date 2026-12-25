// Copyright (C) 2026 Lubos Dolezel
//
// Shared part of the uikit_input_* guest tests. The test runs its checks on a background thread and asks the host
// script tests/uikit_input.sh to make the input: it prints "@click ...", "@key ...", "@wheel ..." lines and then
// waits long enough for the input to arrive through the window system.
#import <UIKit/UIKit.h>
#include <dlfcn.h>
#include <stdio.h>
#include <unistd.h>

static int failures;
static UIWindow *testWindow;

#define M(...) dispatch_sync(dispatch_get_main_queue(), ^{ __VA_ARGS__ })
#define CHECK(c) do { if (!(c)) { failures++; printf("FAIL line %d: %s\n", __LINE__, #c); fflush(stdout); } } while (0)
/* A check of values that are read on the main thread and printed when wrong. */
#define EXPECT(value, expected) do { __block NSString *got; M(got = [(value) copy];); \
	if (![got isEqualToString:(expected)]) { failures++; \
		printf("FAIL line %d: %s is '%s', expected '%s'\n", __LINE__, #value, got.UTF8String, [(expected) UTF8String]); fflush(stdout); } } while (0)

static void pause_(double seconds) { [NSThread sleepForTimeInterval:seconds]; }

static void drive(double wait, NSString *command)
{
	printf("%s\n", command.UTF8String);
	fflush(stdout);
	pause_(wait);
}

/* A point of a view, in window coordinates from the top left corner of the content. */
static CGPoint windowPoint(UIView *view, CGFloat x, CGFloat y)
{
	__block CGPoint point;
	M(point = [view convertPoint:CGPointMake(x, y) toView:nil];);
	return point;
}

/* count clicks in a row; modifiers is "-" or names joined by "+" */
static void click(CGPoint p, int count, NSString *modifiers)
{
	pause_(0.6);	/* not a continuation of the click before */
	/* A modifier is held by a key press that takes a moment to arrive. */
	drive(0.5 + 0.15 * count + ([modifiers isEqualToString:@"-"] ? 0 : 1.5), [NSString stringWithFormat:@"@click %d %d %d %@", (int)p.x, (int)p.y, count, modifiers]);
}

static void drag(CGPoint from, CGPoint to)
{
	pause_(0.6);
	drive(1.2, [NSString stringWithFormat:@"@drag %d %d %d %d", (int)from.x, (int)from.y, (int)to.x, (int)to.y]);
}

/* notches of the wheel; positive moves towards the end of the content */
static void wheel(CGPoint p, int notches)
{
	drive(1.0, [NSString stringWithFormat:@"@wheel %d %d %d", (int)p.x, (int)p.y, notches]);
}

/* A key by its X11 keysym name and evdev code. */
static void key(NSString *modifiers, NSString *keysym, int code)
{
	/* A key of the Wayland injector arrives after its own start-up. */
	drive(0.9, [NSString stringWithFormat:@"@key %@ %@ %d", modifiers, keysym, code]);
}

#define LEFT(m) key(m, @"Left", 105)
#define RIGHT(m) key(m, @"Right", 106)
#define UP(m) key(m, @"Up", 103)
#define DOWN(m) key(m, @"Down", 108)

static void runTest(void);

@interface TestDelegate : UIResponder <UIApplicationDelegate>
@end
@implementation TestDelegate
- (BOOL)application:(UIApplication *)application didFinishLaunchingWithOptions:(NSDictionary *)options
{
	testWindow = [[UIWindow alloc] initWithFrame:UIScreen.mainScreen.bounds];
	testWindow.rootViewController = [UIViewController new];
	testWindow.backgroundColor = UIColor.whiteColor;
	[testWindow makeKeyAndVisible];
	dispatch_after(dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC), dispatch_get_global_queue(0, 0), ^{
		/* The height of the content tells the script where it starts in a window that has a menu bar inside. */
		__block CGFloat height;
		M(height = testWindow.bounds.size.height;);
		printf("@ready %s %d\n", NSProcessInfo.processInfo.processName.UTF8String, (int)height);
		fflush(stdout);
		pause_(1.5);
		runTest();
		printf(failures ? "FAILED %d\n" : "PASS\n", failures);
		fflush(stdout);
		exit(failures != 0);
	});
	return YES;
}
@end

int main(int argc, char **argv)
{
	alarm(150);
	@autoreleasepool {
		return UIApplicationMain(argc, argv, nil, @"TestDelegate");
	}
}
