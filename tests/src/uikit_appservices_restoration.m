// State restoration properties, NSUserActivity on responders and the focus
// types, from the documented contracts.  No state is restored and nothing is
// focused.
#import <UIKit/UIKit.h>
#include <stdio.h>
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

int main(void)
{
	@autoreleasepool {
		CHECK([UIStateRestorationViewControllerStoryboardKey isEqual:@"UIStateRestorationViewControllerStoryboard"]);
		CHECK([UIKeyboardFrameEndUserInfoKey isEqual:@"UIKeyboardFrameEndUserInfoKey"]);
		CHECK([UIFocusDidUpdateNotification isEqual:@"UIFocusDidUpdateNotification"]);

		UIViewController *controller = [[UIViewController alloc] init];
		controller.restorationIdentifier = @"root";
		CHECK([controller.restorationIdentifier isEqual:@"root"] && controller.restorationClass == nil);
		UIView *parent = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 10, 10)];
		UIView *child = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 5, 5)];
		parent.restorationIdentifier = @"parent";
		CHECK([parent.restorationIdentifier isEqual:@"parent"]);
		[parent addSubview:child];

		NSUserActivity *activity = [[NSUserActivity alloc] initWithActivityType:@"org.example.view"];
		controller.userActivity = activity;
		CHECK(controller.userActivity == activity);
		controller.userActivity = nil;
		CHECK(controller.userActivity == nil);

		CHECK(!child.canBecomeFocused && !child.focused);
		CHECK(child.parentFocusEnvironment == (id)parent);
		CHECK([UIFocusSystem environment:parent containsEnvironment:child]);
		CHECK(![UIFocusSystem environment:child containsEnvironment:parent]);
		CHECK([UIFocusSystem focusSystemForEnvironment:child].focusedItem == nil);
		UIFocusHaloEffect *halo = [UIFocusHaloEffect effectWithRect:CGRectZero];
		CHECK(halo.position == UIFocusHaloEffectPositionAutomatic);
		child.focusEffect = halo;
		CHECK(child.focusEffect != nil);
		puts("PASS UIKit app services: restoration, activity and focus");
	}
	return 0;
}
