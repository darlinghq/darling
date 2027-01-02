// CFLAGS: -fobjc-arc -Isrc/frameworks/UIKit/include -F/System/iOSSupport/System/Library/Frameworks -framework Foundation -framework UIKit
/* +[UISlider _setAllowsUnsupportedMacIdiomBehavior:] and the launch measurement methods of
 * UIApplication, which News calls, as they behave on macOS 26.7.3. */
#import <UIKit/UIKit.h>
#include <stdio.h>
#include <stdlib.h>

@interface UIView (MacIdiomSPI)
+ (void)_setAllowsUnsupportedMacIdiomBehavior:(BOOL)allows;
+ (BOOL)_allowsUnsupportedMacIdiomBehavior;
@end
@interface UIApplication (TestSPI)
- (BOOL)launchedToTest;
- (NSString *)_launchTestName;
- (void)startedTest:(NSString *)name;
- (BOOL)isRunningTest;
- (BOOL)isRunningTest:(NSString *)name;
@end
@interface MySlider : UISlider
@end
@implementation MySlider
@end

static int failures;
#define CHECK(condition) do { int ok = !!(condition); printf("%s %s\n", ok ? "PASS" : "FAIL", #condition); failures += !ok; } while (0)
#define ALLOWS(cls) [cls _allowsUnsupportedMacIdiomBehavior]

@interface AppDelegate : UIResponder <UIApplicationDelegate>
@end
@implementation AppDelegate
- (BOOL)application:(UIApplication *)application didFinishLaunchingWithOptions:(NSDictionary *)options
{
	CHECK(![application launchedToTest]);
	CHECK([[application _launchTestName] isEqual:@"launch"]);
	CHECK(![application isRunningTest] && ![application isRunningTest:@"launch"]);
	[application startedTest:nil];
	CHECK(![application isRunningTest] && ![application isRunningTest:nil]);
	[application startedTest:@"launch"];
	CHECK([application isRunningTest] && [application isRunningTest:@"launch"]);
	CHECK(![application isRunningTest:@"other"] && ![application isRunningTest:nil]);

	CHECK(!ALLOWS(UIView) && !ALLOWS(UISlider) && !ALLOWS(MySlider));
	[UIView _setAllowsUnsupportedMacIdiomBehavior:YES];
	CHECK(!ALLOWS(UIView) && !ALLOWS(UISlider));
	[UISlider _setAllowsUnsupportedMacIdiomBehavior:YES];
	CHECK(!ALLOWS(UIView) && ALLOWS(UISlider) && ALLOWS(MySlider));
	[UIView _setAllowsUnsupportedMacIdiomBehavior:NO];
	CHECK(ALLOWS(UISlider));
	[MySlider _setAllowsUnsupportedMacIdiomBehavior:NO];
	CHECK(!ALLOWS(UISlider) && !ALLOWS(MySlider));
	[UIButton _setAllowsUnsupportedMacIdiomBehavior:YES];
	CHECK(ALLOWS(UIButton) && !ALLOWS(UISwitch) && !ALLOWS(UISlider));
	[UISwitch _setAllowsUnsupportedMacIdiomBehavior:YES];
	[UIButton _setAllowsUnsupportedMacIdiomBehavior:NO];
	CHECK(!ALLOWS(UIButton) && ALLOWS(UISwitch) && !ALLOWS(UISlider));

	printf("%d failures\n", failures);
	fflush(stdout);
	exit(failures != 0);
}
@end

int main(int argc, char **argv)
{
	@autoreleasepool {
		return UIApplicationMain(argc, argv, nil, @"AppDelegate");
	}
}
