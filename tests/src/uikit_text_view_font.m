/*
 * The font, the text color and the caret of a text view after its text was set: they come from the text at the caret.
 * The same results on macOS 26.7.3 (Catalyst). Prints PASS and exits 0.
 *
 * Copyright (C) 2026 Lubos Dolezel
 */
#import <UIKit/UIKit.h>

static int failures;

static void check(UITextView *view, NSUInteger caret, CGFloat size, BOOL red, const char *what)
{
	NSRange selected = view.selectedRange;
	if (selected.location != caret || view.font.pointSize != size || [view.textColor isEqual:[UIColor redColor]] != red)
	{
		failures++;
		printf("FAIL: %s: caret %d, font %g, red %d; want %d, %g, %d\n", what, (int)selected.location, view.font.pointSize,
			[view.textColor isEqual:[UIColor redColor]], (int)caret, size, red);
	}
}

int main(void)
{
	@autoreleasepool
	{
		NSMutableAttributedString *text = [[NSMutableAttributedString alloc] initWithString:@"abcdef"
			attributes:@{ NSFontAttributeName : [UIFont systemFontOfSize:17], NSForegroundColorAttributeName : [UIColor redColor] }];
		[text addAttribute:NSFontAttributeName value:[UIFont systemFontOfSize:9] range:NSMakeRange(3, 3)];
		NSAttributedString *plain = [[NSAttributedString alloc] initWithString:@"plainplain"];

		UITextView *view = [[UITextView alloc] initWithFrame:CGRectMake(0, 0, 200, 100)];
		check(view, 0, 0, NO, "a new view");
		view.text = @"abc";
		check(view, 3, 0, NO, "plain text");
		view.attributedText = text;
		check(view, 6, 9, YES, "text with attributes");
		view.selectedRange = NSMakeRange(1, 0);
		check(view, 1, 17, YES, "the caret at 1");
		view.attributedText = text;
		check(view, 1, 17, YES, "the same text again");
		view.selectedRange = NSMakeRange(3, 0);
		check(view, 3, 17, YES, "the caret at 3");
		view.selectedRange = NSMakeRange(3, 2);
		check(view, 3, 9, YES, "a selection from 3");
		view.attributedText = plain;
		check(view, 10, 0, NO, "text without attributes");
		view.attributedText = text;
		view.attributedText = [[NSAttributedString alloc] initWithString:@""];
		check(view, 0, 17, YES, "empty text");
		view.text = @"xyz";
		check(view, 3, 17, YES, "plain text after it");

		view.attributedText = text;
		view.font = [UIFont systemFontOfSize:20];
		check(view, 6, 20, YES, "a font for all of the text");
		if ([[view.attributedText attribute:NSFontAttributeName atIndex:0 effectiveRange:NULL] pointSize] != 20)
		{
			failures++;
			printf("FAIL: the first character did not take the font\n");
		}
	}
	printf(failures ? "FAIL\n" : "PASS\n");
	return failures != 0;
}
