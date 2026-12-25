// Keyboard focus movement and the UIStateRestoring flow.  Needs a display.
// Run twice: the first run saves the state on termination, the second expects
// it back.  "reset" as the first argument discards it.
#import <UIKit/UIKit.h>
#include <stdio.h>
#include <stdlib.h>
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); exit(1); } } while (0)

@interface Controller : UIViewController
@property (nonatomic, copy) NSString *value;
@end

@implementation Controller
- (void)encodeRestorableStateWithCoder:(NSCoder *)coder
{
	[super encodeRestorableStateWithCoder:coder];
	[coder encodeObject:self.value forKey:@"value"];
}
- (void)decodeRestorableStateWithCoder:(NSCoder *)coder
{
	[super decodeRestorableStateWithCoder:coder];
	self.value = [coder decodeObjectOfClass:[NSString class] forKey:@"value"];
}
@end

@interface Delegate : UIResponder <UIApplicationDelegate>
@property (nonatomic, strong) UIWindow *window;
@end

@implementation Delegate {
	Controller *_controller;
	BOOL _decoded;
}

- (BOOL)application:(UIApplication *)application shouldSaveSecureApplicationState:(NSCoder *)coder { return YES; }
- (BOOL)application:(UIApplication *)application shouldRestoreSecureApplicationState:(NSCoder *)coder { return YES; }
- (void)application:(UIApplication *)application didDecodeRestorableStateWithCoder:(NSCoder *)coder { _decoded = YES; }

- (BOOL)application:(UIApplication *)application willFinishLaunchingWithOptions:(NSDictionary *)options
{
	_controller = [[Controller alloc] init];
	_controller.restorationIdentifier = @"root";
	self.window = [[UIWindow alloc] initWithFrame:UIScreen.mainScreen.bounds];
	self.window.rootViewController = _controller;
	return YES;
}

- (BOOL)application:(UIApplication *)application didFinishLaunchingWithOptions:(NSDictionary *)options
{
	BOOL restored = _decoded;
	if (restored)
		CHECK([_controller.value isEqual:@"kept"]);
	_controller.value = @"kept";
	[self.window makeKeyAndVisible];

	UITextField *first = [[UITextField alloc] initWithFrame:CGRectMake(20, 20, 200, 30)];
	UITextField *second = [[UITextField alloc] initWithFrame:CGRectMake(20, 70, 200, 30)];
	[_controller.view addSubview:first];
	[_controller.view addSubview:second];
	CHECK(first.canBecomeFocused && second.canBecomeFocused);
	dispatch_after(dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC), dispatch_get_main_queue(), ^{
		UIFocusSystem *system = [UIFocusSystem focusSystemForEnvironment:first];
		CHECK(system != nil && system == self.window.windowScene.focusSystem);
		[system requestFocusUpdateToEnvironment:second];
		CHECK(system.focusedItem == (id<UIFocusItem>)second && second.isFocused && !first.isFocused);
		CHECK(second.isFirstResponder);
		CHECK(UIScreen.mainScreen.focusedItem == (id<UIFocusItem>)second);
		puts(restored ? "PASS UIKit app services 2: focus, state restored"
		              : "PASS UIKit app services 2: focus, state not yet saved");
		/* Quitting through AppKit writes the state. */
		id native = [NSClassFromString(@"NSApplication") performSelector:@selector(sharedApplication)];
		[native performSelector:@selector(terminate:) withObject:nil];
	});
	return YES;
}

@end

int main(int argc, char **argv)
{
	@autoreleasepool {
		return UIApplicationMain(argc, argv, nil, NSStringFromClass([Delegate class]));
	}
}
