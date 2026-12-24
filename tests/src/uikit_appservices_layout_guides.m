// The keyboard layout guide with no keyboard on screen (documented: its top is
// the bottom of the safe area) and the focus guide's values.
#import <UIKit/UIKit.h>
#include <stdio.h>
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

int main(void)
{
	@autoreleasepool {
		UIView *view = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 200, 100)];
		UIKeyboardLayoutGuide *guide = view.keyboardLayoutGuide;
		CHECK(guide != nil && guide == view.keyboardLayoutGuide && guide.usesBottomSafeArea);
		[view layoutIfNeeded];
		CHECK(guide.layoutFrame.origin.y == 100 && guide.layoutFrame.size.height == 0);
		CHECK(guide.layoutFrame.size.width == 200);
		UIFocusGuide *focus = [[UIFocusGuide alloc] init];
		CHECK(focus.enabled && focus.preferredFocusEnvironments.count == 0);
		puts("PASS UIKit app services: layout guides");
	}
	return 0;
}
