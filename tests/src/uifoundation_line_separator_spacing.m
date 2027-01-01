// Copyright (C) 2026 Lubos Dolezel
//
// Paragraph spacing, after and before, belongs to paragraphs: a line separator ends its line only, so the next line
// is in the same paragraph and neither applies (NSParagraphStyle; the heights were observed on macOS 26.7.3, black box).
#import <AppKit/AppKit.h>
#include <math.h>
#include <stdio.h>

static int failures;

static void expect(NSString *what, CGFloat found, CGFloat wanted) {
	if (fabs(found - wanted) > 0.01) {
		printf("FAIL: %s: %g, expected %g\n", [what UTF8String], found, wanted);
		failures++;
	}
}

static NSDictionary *attributes(CGFloat lineSpacing, CGFloat before, CGFloat after) {
	NSMutableParagraphStyle *style = [[[NSMutableParagraphStyle alloc] init] autorelease];
	[style setLineSpacing: lineSpacing];
	[style setParagraphSpacingBefore: before];
	[style setParagraphSpacing: after];
	return @{NSFontAttributeName: [NSFont fontWithName: @"Helvetica" size: 20], NSParagraphStyleAttributeName: style};
}

// The heights of the first two lines. A line may have several fragments side by side, with the same top.
static void measure(NSLayoutManager *layout, NSTextContainer *container, CGFloat heights[2]) {
	[layout ensureLayoutForTextContainer: container];
	NSUInteger glyph = 0, lines = 0;
	CGFloat top = -1;
	heights[0] = heights[1] = -1;
	while (lines < 2 && glyph < [layout numberOfGlyphs]) {
		NSRange range;
		NSRect fragment = [layout lineFragmentRectForGlyphAtIndex: glyph effectiveRange: &range];
		if (NSMinY(fragment) != top) {
			top = NSMinY(fragment);
			heights[lines++] = NSHeight(fragment);
		}
		glyph = NSMaxRange(range);
	}
}

static void inLayoutManager(NSString *string, NSDictionary *with, CGFloat heights[2]) {
	NSTextStorage *storage = [[[NSTextStorage alloc] initWithString: string attributes: with] autorelease];
	NSLayoutManager *layout = [[[NSLayoutManager alloc] init] autorelease];
	NSTextContainer *container = [[[NSTextContainer alloc] initWithContainerSize: NSMakeSize(300, 1000)] autorelease];
	[storage addLayoutManager: layout];
	[layout addTextContainer: container];
	measure(layout, container, heights);
}

static void inTextView(NSString *string, NSDictionary *with, CGFloat heights[2]) {
	NSTextView *view = [[[NSTextView alloc] initWithFrame: NSMakeRect(0, 0, 300, 300)] autorelease];
	[[view textStorage] setAttributedString: [[[NSAttributedString alloc] initWithString: string attributes: with] autorelease]];
	measure([view layoutManager], [view textContainer], heights);
}

int main(void) {
	@autoreleasepool {
		[NSApplication sharedApplication];
		CGFloat found[2];
		inLayoutManager(@"HH", attributes(0, 0, 0), found);
		CGFloat line = found[0];
		NSDictionary *with = attributes(5, 3, 9);
		NSString *separators[] = {@"\n", @"\r", @"\r\n", @"\u2029", @"\u2028"};
		const char *names[] = {"newline", "carriage return", "CR LF", "paragraph separator", "line separator"};
		for (int i = 0; i < 5; i++) {
			BOOL paragraph = i < 4;
			NSString *string = [NSString stringWithFormat: @"HH%@HH", separators[i]];
			for (int view = 0; view < 2; view++) {
				(view ? inTextView : inLayoutManager)(string, with, found);
				NSString *what = [NSString stringWithFormat: @"%s, %s", names[i], view ? "text view" : "layout manager"];
				expect([what stringByAppendingString: @", first line"], found[0], line + 5 + (paragraph ? 9 : 0));
				expect([what stringByAppendingString: @", second line"], found[1], line + (paragraph ? 3 : 0));
			}
		}

		// String drawing, which keeps lines apart with line separators when it truncates.
		NSStringDrawingOptions options = NSStringDrawingUsesLineFragmentOrigin;
		NSDictionary *plain = attributes(5, 3, 9);
		CGFloat one = [@"HH" boundingRectWithSize: NSMakeSize(200, 150) options: options attributes: plain context: nil].size.height;
		expect(@"measured, newline", [@"HH\nHH" boundingRectWithSize: NSMakeSize(200, 150) options: options attributes: plain context: nil].size.height, 2 * one + 5 + 9 + 3);
		expect(@"measured, line separator", [@"HH\u2028HH" boundingRectWithSize: NSMakeSize(200, 150) options: options attributes: plain context: nil].size.height, 2 * one + 5);
		expect(@"measured, line separator at the end", [@"HH\u2028" boundingRectWithSize: NSMakeSize(200, 150) options: options attributes: plain context: nil].size.height, 2 * one + 5);
		// one word on each line, room for two lines
		expect(@"measured, truncated to two lines", [@"HHHHHHHHHH HHHHHHHHHH HHHHHHHHHH" boundingRectWithSize: NSMakeSize(200, 2 * one + 5 + 2)
		       options: options | NSStringDrawingTruncatesLastVisibleLine attributes: plain context: nil].size.height, 2 * one + 5);
	}
	printf(failures ? "FAILED\n" : "PASS\n");
	return failures != 0;
}
