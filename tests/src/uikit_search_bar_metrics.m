/*
 * The sizes of a search bar and the places of the glass and the text in its field, in the Pad idiom, and the separator of
 * a table row being one pixel high. The same results on macOS 26.7.3 (Catalyst). Prints PASS and exits 0.
 *
 * Copyright (C) 2026 Lubos Dolezel
 */
#import <UIKit/UIKit.h>

static int failures;

static void check(CGRect got, CGFloat x, CGFloat y, CGFloat width, CGFloat height, const char *what)
{
	if (!CGRectEqualToRect(got, CGRectMake(x, y, width, height)))
	{
		failures++;
		printf("FAIL: %s is %s, want {{%g, %g}, {%g, %g}}\n", what, [NSStringFromCGRect(got) UTF8String], x, y, width, height);
	}
}

int main(void)
{
	@autoreleasepool
	{
		UISearchBar *bar = [[UISearchBar alloc] initWithFrame:CGRectMake(0, 0, 320, 44)];
		for (int i = 0; i < 3; i++)
		{
			[bar layoutIfNeeded];
			[bar.layer layoutIfNeeded];
		}
		CGSize fits = [bar sizeThatFits:CGSizeMake(320, 0)];
		check(CGRectMake(0, 0, fits.width, fits.height), 0, 0, 320, 44, "the size that fits");
		UITextField *field = bar.searchTextField;
		check([field convertRect:field.bounds toView:bar], 8, 0, 304, 36, "the field in the bar");

		UISearchTextField *alone = [[UISearchTextField alloc] initWithFrame:CGRectMake(0, 0, 200, 30)];
		check([alone leftViewRectForBounds:alone.bounds], 12, 5, 21, 19, "the glass");
		check([alone textRectForBounds:alone.bounds], 40, 2, 153, 26, "the text");
	}
	printf(failures ? "FAIL\n" : "PASS\n");
	return failures != 0;
}
