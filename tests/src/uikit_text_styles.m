/* Copyright (C) 2026 Lubos Dolezel
 *
 * Text styles and font metrics of a Mac Catalyst process;
 * the expected values were read on macOS 27.3. */
#import <UIKit/UIKit.h>
#include <stdio.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

int main(void)
{
	@autoreleasepool {
		CHECK([UIFontTextStyleLargeTitle isEqualToString:@"UICTFontTextStyleTitle0"]);
		CHECK([UIFontTextStyleSubheadline isEqualToString:@"UICTFontTextStyleSubhead"]);
		CHECK([UIFontTextStyleBody isEqualToString:@"UICTFontTextStyleBody"]);
		CHECK([UIFontDescriptorTextStyleAttribute isEqualToString:@"NSCTFontUIUsageAttribute"]);

		CHECK([[UIFont preferredFontForTextStyle:UIFontTextStyleBody] pointSize] == 17);
		CHECK([[UIFont preferredFontForTextStyle:UIFontTextStyleLargeTitle] pointSize] == 34);
		CHECK([[UIFont preferredFontForTextStyle:UIFontTextStyleCaption2] pointSize] == 11);
		CHECK([[UIFontDescriptor preferredFontDescriptorWithTextStyle:UIFontTextStyleHeadline] pointSize] == 17);

		UIFontMetrics *metrics = [UIFontMetrics metricsForTextStyle:UIFontTextStyleBody];
		CHECK([metrics scaledValueForValue:100] == 100);
		CHECK([[UIFontMetrics defaultMetrics] scaledValueForValue:17] == 17);
		CHECK([[metrics scaledFontForFont:[UIFont systemFontOfSize:20] maximumPointSize:18] pointSize] == 18);
	}
	puts("PASS");
	return 0;
}
