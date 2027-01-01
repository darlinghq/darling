/* Copyright (C) 2026 Lubos Dolezel
 *
 * Text styles, font metrics and text content types of a Mac Catalyst process;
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
		CHECK([UITextContentTypeName isEqualToString:@"name"]);
		CHECK([UITextContentTypeEmailAddress isEqualToString:@"email"]);
		CHECK([UITextContentTypeAddressCityAndState isEqualToString:@"address-level1+2"]);
		CHECK([UITextContentTypeOneTimeCode isEqualToString:@"one-time-code"]);
		CHECK([UITextFieldDidEndEditingReasonKey isEqualToString:@"UITextFieldEndEditingReasonKey"]);

		CHECK([[UIFont preferredFontForTextStyle:UIFontTextStyleBody] pointSize] == 17);
		CHECK([[UIFont preferredFontForTextStyle:UIFontTextStyleLargeTitle] pointSize] == 34);
		CHECK([[UIFont preferredFontForTextStyle:UIFontTextStyleCaption2] pointSize] == 11);
		CHECK([[UIFontDescriptor preferredFontDescriptorWithTextStyle:UIFontTextStyleHeadline] pointSize] == 17);

		/* Mac Catalyst has one size for all content size categories, unlike iOS. */
		UITraitCollection *large = [UITraitCollection traitCollectionWithPreferredContentSizeCategory:
			UIContentSizeCategoryExtraExtraExtraLarge];
		CHECK([[UIFont preferredFontForTextStyle:UIFontTextStyleBody compatibleWithTraitCollection:large] pointSize] == 17);
		CHECK([[UIFontDescriptor preferredFontDescriptorWithTextStyle:UIFontTextStyleBody
			compatibleWithTraitCollection:large] pointSize] == 17);

		UIFontMetrics *metrics = [UIFontMetrics metricsForTextStyle:UIFontTextStyleBody];
		CHECK([metrics scaledValueForValue:100] == 100);
		CHECK([[UIFontMetrics defaultMetrics] scaledValueForValue:17] == 17);
		CHECK([[metrics scaledFontForFont:[UIFont systemFontOfSize:20] maximumPointSize:18] pointSize] == 18);
	}
	puts("PASS");
	return 0;
}
