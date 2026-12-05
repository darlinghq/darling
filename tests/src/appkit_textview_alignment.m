// CFLAGS: -framework AppKit
// NSTextView alignment changes all selected paragraphs without changing the
// original selection or unrelated paragraph style fields.
#import <AppKit/AppKit.h>
#include <stdio.h>

int main(void)
{
	@autoreleasepool {
		NSTextView *view = [[NSTextView alloc] initWithFrame:NSMakeRect(0, 0, 300, 100)];
		[view setString:@"first paragraph\nsecond paragraph\nthird paragraph"];
		NSString *string = [view string];
		NSMutableParagraphStyle *firstBefore =
			[[[NSParagraphStyle defaultParagraphStyle] mutableCopy] autorelease];
		[firstBefore setParagraphSpacingBefore:7];
		[[view textStorage] addAttribute:NSParagraphStyleAttributeName value:firstBefore
			range:NSMakeRange(0, 16)];
		NSUInteger thirdLocation = [string rangeOfString:@"third"].location;
		NSParagraphStyle *thirdBefore = [[view textStorage]
			attribute:NSParagraphStyleAttributeName atIndex:thirdLocation effectiveRange:NULL];
		NSTextAlignment outsideAlignment = thirdBefore ? thirdBefore.alignment :
			[NSParagraphStyle defaultParagraphStyle].alignment;
		NSRange originalSelection = NSMakeRange(2, 28);
		[view setSelectedRange:originalSelection];
		[view alignCenter:nil];

		NSParagraphStyle *first = [[view textStorage] attribute:NSParagraphStyleAttributeName
			atIndex:0 effectiveRange:NULL];
		NSParagraphStyle *second = [[view textStorage] attribute:NSParagraphStyleAttributeName
			atIndex:20 effectiveRange:NULL];
		NSParagraphStyle *third = [[view textStorage] attribute:NSParagraphStyleAttributeName
			atIndex:thirdLocation effectiveRange:NULL];
		BOOL ok = first.alignment == NSCenterTextAlignment &&
			first.paragraphSpacingBefore == 7 &&
			second.alignment == NSCenterTextAlignment &&
			(third ? third.alignment : [NSParagraphStyle defaultParagraphStyle].alignment) ==
			outsideAlignment && NSEqualRanges([view selectedRange], originalSelection);
		printf("%s\n", ok ? "PASS" : "FAIL");
		[view release];
		return ok ? 0 : 1;
	}
}
