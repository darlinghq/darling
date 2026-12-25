// Copyright (C) 2026 Lubos Dolezel
//
// Guest test: UILabel, UITextField and UITextView adopt UIContentSizeCategoryAdjusting (iOS 10).
// adjustsFontForContentSizeCategory is NO by default and keeps what is set. A Mac Catalyst process does not scale
// fonts with the content size category, so setting it leaves a preferred font as it is.
#import <UIKit/UIKit.h>
#include <stdio.h>
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

int main(void)
{
	@autoreleasepool {
		UIFont *body = [UIFont preferredFontForTextStyle:UIFontTextStyleBody];
		NSArray *views = @[ [[UILabel alloc] initWithFrame:CGRectZero], [[UITextField alloc] initWithFrame:CGRectZero],
			[[UITextView alloc] initWithFrame:CGRectZero] ];
		for (UIView<UIContentSizeCategoryAdjusting> *view in views) {
			CHECK([view conformsToProtocol:@protocol(UIContentSizeCategoryAdjusting)]);
			CHECK(![view adjustsFontForContentSizeCategory]);
			[(id)view setFont:body];
			[view setAdjustsFontForContentSizeCategory:YES];
			CHECK([view adjustsFontForContentSizeCategory]);
			CHECK([[(id)view font] isEqual:body]);
			[view setAdjustsFontForContentSizeCategory:NO];
			CHECK(![view adjustsFontForContentSizeCategory]);
		}
	}
	printf("OK: content size category adjusting\n");
	return 0;
}
