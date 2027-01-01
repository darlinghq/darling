// Copyright (C) 2026 Lubos Dolezel
//
// The size a label asks for: one line takes its whole text at any width, several lines keep to the width. The program
// passes on macOS 27.3 (Mac Catalyst, both idioms).
#import <UIKit/UIKit.h>
#include <math.h>
#include <stdio.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static UILabel *makeLabel(NSString *text, NSInteger lines, BOOL adjusts)
{
	UILabel *label = [[UILabel alloc] initWithFrame:CGRectZero];
	label.font = [UIFont boldSystemFontOfSize:12];
	label.numberOfLines = lines;
	label.adjustsFontSizeToFitWidth = adjusts;
	label.minimumScaleFactor = adjusts ? 0.75 : 0;
	label.text = text;
	return label;
}

int main(void)
{
	@autoreleasepool {
		for (int adjusts = 0; adjusts < 2; adjusts++) {
			UILabel *label = makeLabel(@"Today", 1, adjusts);
			[label sizeToFit];
			CGSize small = label.bounds.size;
			label.text = @"Thu, Dec 24";
			CGSize whole = [label intrinsicContentSize];
			CHECK(whole.width > small.width + 20);
			CHECK(CGSizeEqualToSize([label sizeThatFits:CGSizeMake(small.width, 100)], whole));
			CHECK(CGSizeEqualToSize([label sizeThatFits:CGSizeZero], whole));
			[label sizeToFit];
			CHECK(CGSizeEqualToSize(label.bounds.size, whole));

			label = makeLabel(@"Thu, Dec 24", 0, adjusts);
			CGSize wrapped = [label sizeThatFits:CGSizeMake(small.width, 1000)];
			CHECK(wrapped.width <= small.width && wrapped.height >= 2 * whole.height);
			CHECK(fabs([label sizeThatFits:CGSizeZero].width - whole.width) < 0.01);
		}
	}
	/* The blanks at the end of a line count, up to the width asked for (macOS 27.3, Mac Catalyst). */
	@autoreleasepool {
		CGFloat text = [makeLabel(@"Menu", 0, NO) sizeThatFits:CGSizeZero].width;
		for (NSInteger lines = 0; lines < 3; lines++) {
			UILabel *label = makeLabel(@"Menu   ", lines, NO);
			CGFloat whole = [label intrinsicContentSize].width;
			CHECK(whole > text + 5);
			CHECK([label sizeThatFits:CGSizeMake(200, 1000)].width == whole);
			CHECK([label sizeThatFits:CGSizeMake(text + 2, 1000)].width == (lines == 1 ? whole : text + 2));
			CHECK([label sizeThatFits:CGSizeMake(text + 2, 1000)].height == [label intrinsicContentSize].height);
		}
	}
	printf(g_failures ? "%d failures\n" : "OK\n", g_failures);
	return g_failures != 0;
}
