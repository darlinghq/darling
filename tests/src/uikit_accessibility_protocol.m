/* The accessibility informal protocol, its constants, containers, elements and
 * custom actions.  Expected values were read from a Mac Catalyst process on
 * macOS 27.3. */
#import <UIKit/UIKit.h>
#include <dlfcn.h>
#include <stdio.h>
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

static void *uikit;
#define CONSTANT(type, name) (*(type *)dlsym(uikit, #name))
#define STRING(name) (*(NSString *__unsafe_unretained *)dlsym(uikit, #name))
#define FUNCTION(name) ((__typeof__(&name))dlsym(uikit, #name))
#define NEW(cls) [[NSClassFromString(@#cls) alloc] init]

@interface Target : NSObject
@property (nonatomic) NSInteger calls;
@end
@implementation Target
- (BOOL)refuse:(id)action { _calls++; return NO; }
@end

int main(void)
{
	@autoreleasepool {
		uikit = dlopen("/System/iOSSupport/System/Library/Frameworks/UIKit.framework/UIKit", RTLD_NOW);
		if (!uikit) { fprintf(stderr, "dlopen: %s\n", dlerror()); return 2; }

		CHECK(CONSTANT(uint64_t, UIAccessibilityTraitButton) == 0x1);
		CHECK(CONSTANT(uint64_t, UIAccessibilityTraitHeader) == 0x10000);
		CHECK(CONSTANT(uint64_t, UIAccessibilityTraitToggleButton) == 0x20000000000000ULL);
		CHECK(CONSTANT(uint32_t, UIAccessibilityScreenChangedNotification) == 1000);
		CHECK(CONSTANT(uint32_t, UIAccessibilityAnnouncementNotification) == 1008);
		CHECK([STRING(UIAccessibilityVoiceOverStatusDidChangeNotification)
			isEqualToString:@"UIAccessibilityVoiceOverTouchStatusChanged"]);

		NSObject *object = [[NSObject alloc] init];
		CHECK(!object.isAccessibilityElement && object.accessibilityLabel == nil);
		CHECK(object.accessibilityElementCount == 0 && [object indexOfAccessibilityElement:object] == NSNotFound);
		CHECK(object.accessibilityUserInputLabels.count == 0);
		CHECK(![object accessibilityActivate] && ![object accessibilityPerformEscape]);
		object.accessibilityLabel = @"x";
		CHECK([object.accessibilityAttributedLabel.string isEqualToString:@"x"]);
		object.accessibilityAttributedLabel = [[NSAttributedString alloc] initWithString:@"y"];
		CHECK([object.accessibilityLabel isEqualToString:@"y"]);
		object.accessibilityLabelBlock = ^{ return @"z"; };
		CHECK([object.accessibilityLabel isEqualToString:@"z"]);

		UIView *view = [[NSClassFromString(@"UIView") alloc] initWithFrame:CGRectMake(1, 2, 30, 40)];
		CHECK(CGRectEqualToRect(view.accessibilityFrame, CGRectZero));
		view.accessibilityIdentifier = @"v";
		CHECK([view.accessibilityIdentifier isEqualToString:@"v"]);

		UIAccessibilityElement *element =
			[[NSClassFromString(@"UIAccessibilityElement") alloc] initWithAccessibilityContainer:view];
		CHECK(element.isAccessibilityElement && element.accessibilityContainer == view);
		element.accessibilityFrameInContainerSpace = CGRectMake(1, 1, 2, 2);
		CHECK(CGRectEqualToRect(element.accessibilityFrame, CGRectZero));
		element.accessibilityFrame = CGRectMake(0, 0, 4, 6);
		CHECK(CGPointEqualToPoint(element.accessibilityActivationPoint, CGPointMake(2, 3)));
		view.accessibilityElements = @[element];
		CHECK(view.accessibilityElements.firstObject == element);

		Class actionClass = NSClassFromString(@"UIAccessibilityCustomAction");
		Target *target = [[Target alloc] init];
		UIAccessibilityCustomAction *action =
			[[actionClass alloc] initWithName:@"Delete" target:target selector:@selector(refuse:)];
		CHECK([action.name isEqualToString:@"Delete"] && action.target == target);

		CHECK(FUNCTION(UIContentSizeCategoryIsAccessibilityCategory)(
			STRING(UIContentSizeCategoryAccessibilityMedium)));
		CHECK(!FUNCTION(UIContentSizeCategoryIsAccessibilityCategory)(STRING(UIContentSizeCategoryLarge)));
		CHECK(FUNCTION(UIContentSizeCategoryCompareToCategory)(STRING(UIContentSizeCategoryLarge),
			STRING(UIContentSizeCategorySmall)) == NSOrderedDescending);
		CHECK(!FUNCTION(UIAccessibilityIsVoiceOverRunning)());
		CHECK(FUNCTION(UIAccessibilityFocusedElement)(nil) == nil);
		puts("PASS");
	}
	return 0;
}
