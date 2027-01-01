/* Copyright (C) 2026 Lubos Dolezel
 *
 * The effective range answered for glyphs that have no line fragment: the text a full container leaves over, and
 * indexes past the last glyph. Values observed on macOS 26.7.3 x86_64. */
#import <AppKit/AppKit.h>
#include <stdio.h>

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

static BOOL is(NSRange range, NSUInteger location, NSUInteger length)
{
	return range.location == location && range.length == length;
}

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	NSMutableString *text = [NSMutableString string];
	for (int i = 0; i < 40; i++)
		[text appendString:@"some words "];
	NSUInteger count = [text length];
	NSTextStorage *storage = [[NSTextStorage alloc] initWithString:text];
	NSLayoutManager *manager = [[NSLayoutManager alloc] init];
	[storage addLayoutManager:manager];
	NSTextContainer *container = [[NSTextContainer alloc] initWithContainerSize:NSMakeSize(150, 40)];
	[manager addTextContainer:container];

	NSRange line = {7, 7}, used = {7, 7}, held = {7, 7};
	NSRange laid = [manager glyphRangeForTextContainer:container];
	CHECK(laid.location == 0 && laid.length > 0 && laid.length < count);
	NSUInteger end = NSMaxRange(laid);

	for (int i = 0; i < 2; i++) {
		NSUInteger index = i == 0 ? end : count - 1;
		CHECK(NSEqualRects([manager lineFragmentRectForGlyphAtIndex:index effectiveRange:&line], NSZeroRect));
		CHECK(is(line, end, count - end));
		CHECK(NSEqualRects([manager lineFragmentUsedRectForGlyphAtIndex:index effectiveRange:&used], NSZeroRect));
		CHECK(is(used, end, count - end));
		CHECK([manager textContainerForGlyphAtIndex:index effectiveRange:&held] == nil);
		CHECK(is(held, end, count - end));
	}

	/* Walking the lines by their ranges covers the text once and ends. */
	NSUInteger next = 0, steps = 0;
	while (next < count && steps++ < count) {
		[manager lineFragmentRectForGlyphAtIndex:next effectiveRange:&line];
		CHECK(line.location == next && line.length > 0);
		next = NSMaxRange(line);
	}
	CHECK(next == count);

	held = NSMakeRange(7, 7);
	for (NSUInteger index = count; index < count + 9; index += 8) {
		CHECK(NSEqualRects([manager lineFragmentRectForGlyphAtIndex:index effectiveRange:&line], NSZeroRect));
		CHECK(is(line, NSNotFound, 0));
		CHECK(NSEqualRects([manager lineFragmentUsedRectForGlyphAtIndex:index effectiveRange:&used], NSZeroRect));
		CHECK(is(used, NSNotFound, 0));
		CHECK([manager textContainerForGlyphAtIndex:index effectiveRange:&held] == nil);
		CHECK(is(held, 7, 7));
	}

	printf(failures ? "%d FAILED\n" : "ALL PASSED\n", failures);
	[pool drain];
	return failures != 0;
}
