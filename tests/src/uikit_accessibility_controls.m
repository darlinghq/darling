/* What UIKit's controls report to assistive technologies, and what adjusting
 * them does.  Traits of labels, buttons, switches and image views match a Mac
 * Catalyst process on macOS 27.3; values are Darling's defaults. */
#import <UIKit/UIKit.h>
#include <dlfcn.h>
#include <stdio.h>
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)
#define NEW(cls) ((cls *)[[NSClassFromString(@#cls) alloc] initWithFrame:CGRectMake(0, 0, 100, 30)])

int main(void)
{
	@autoreleasepool {
		if (!dlopen("/System/iOSSupport/System/Library/Frameworks/UIKit.framework/UIKit", RTLD_NOW)) {
			fprintf(stderr, "dlopen: %s\n", dlerror());
			return 2;
		}
		UILabel *label = NEW(UILabel);
		label.text = @"Hi";
		CHECK(label.isAccessibilityElement && [label.accessibilityLabel isEqualToString:@"Hi"]);
		CHECK(label.accessibilityTraits == 0x40);

		UIButton *button = NEW(UIButton);
		[button setTitle:@"OK" forState:UIControlStateNormal];
		CHECK(button.isAccessibilityElement && [button.accessibilityLabel isEqualToString:@"OK"]);
		CHECK(button.accessibilityTraits == 0x1);
		button.enabled = NO;
		CHECK(button.accessibilityTraits == (0x1 | 0x100));

		UISwitch *toggle = NEW(UISwitch);
		CHECK([toggle.accessibilityValue isEqualToString:@"0"]);
		toggle.on = YES;
		CHECK([toggle.accessibilityValue isEqualToString:@"1"]);

		UISlider *slider = NEW(UISlider);
		slider.value = 0.5f;
		CHECK([slider.accessibilityValue isEqualToString:@"50%"]);
		CHECK(slider.accessibilityTraits & 0x1000);
		[slider accessibilityIncrement];
		CHECK(slider.value > 0.59f && slider.value < 0.61f);

		/* With ticks, a step goes to the next one, and stays in the enabled range. */
		UISliderTrackConfiguration *track = [NSClassFromString(@"UISliderTrackConfiguration") configurationWithNumberOfTicks:3];
		slider.trackConfiguration = track;
		slider.value = 0;
		[slider accessibilityIncrement];
		CHECK(slider.value == 0.5f);
		[slider accessibilityIncrement];
		CHECK(slider.value == 1);
		[slider accessibilityIncrement];
		CHECK(slider.value == 1);
		[slider accessibilityDecrement];
		CHECK(slider.value == 0.5f);
		track.minimumEnabledValue = 0.25f;
		track.maximumEnabledValue = 0.75f;
		slider.trackConfiguration = track;
		[slider accessibilityDecrement];
		CHECK(slider.value == 0.25f);
		[slider accessibilityIncrement];
		[slider accessibilityIncrement];
		CHECK(slider.value == 0.75f);
		/* The limit follows a maximum that changes. */
		slider.maximumValue = 0.8f;
		CHECK(slider.value > 0.59f && slider.value < 0.61f);
		/* A value below the enabled range can be set, but a decrement does not raise it. */
		slider.value = 0;
		[slider accessibilityDecrement];
		CHECK(slider.value == 0);

		UITextField *field = NEW(UITextField);
		field.placeholder = @"Name";
		field.text = @"Bob";
		CHECK([field.accessibilityLabel isEqualToString:@"Name"] && [field.accessibilityValue isEqualToString:@"Bob"]);
		field.secureTextEntry = YES;
		CHECK(![field.accessibilityValue isEqualToString:@"Bob"] && field.accessibilityValue.length == 3);
		puts("PASS");
	}
	return 0;
}
