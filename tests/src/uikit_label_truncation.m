/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Where a UILabel cuts text that does not fit, and the style properties it takes
 * from an attributed text.  What a label shows is told
 * by comparing its drawing with those of labels that hold the candidates.  Passes on macOS 26.7.3 (Mac
 * Catalyst).
 */
#import <UIKit/UIKit.h>

static int failures;
static void check(BOOL ok, NSString *what)
{
	if (!ok) {
		failures++;
		printf("FAIL: %s\n", [what UTF8String]);
	}
}

static UILabel *label(NSString *text, NSInteger lines, NSLineBreakMode mode, CGFloat width, CGFloat height)
{
	UILabel *label = [[UILabel alloc] initWithFrame:CGRectMake(0, 0, width, height)];
	label.font = [UIFont systemFontOfSize:13];
	label.numberOfLines = lines;
	label.lineBreakMode = mode;
	label.text = text;
	return label;
}

static NSData *pixels(UILabel *label)
{
	size_t width = label.bounds.size.width, height = label.bounds.size.height;
	NSMutableData *data = [NSMutableData dataWithLength:width * height * 4];
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate([data mutableBytes], width, height, 8, width * 4, space,
	                                             (CGBitmapInfo)kCGImageAlphaPremultipliedLast);
	CGContextTranslateCTM(context, 0, height);
	CGContextScaleCTM(context, 1, -1);
	UIGraphicsPushContext(context);
	[label drawTextInRect:label.bounds];
	UIGraphicsPopContext();
	CGContextRelease(context);
	CGColorSpaceRelease(space);
	return data;
}

/* How far apart two drawings of one line are: the difference of the ink in
 * their columns.  A cut line can be drawn a fraction of a pixel off one that
 * holds the same text itself. */
static double distance(NSData *a, NSData *b, size_t width)
{
	const uint8_t *x = [a bytes], *y = [b bytes];
	size_t height = [a length] / 4 / width;
	double sumA = 0, sumB = 0, difference = 0;
	for (size_t column = 0; column < width; column++) {
		for (size_t row = 0; row < height; row++) {
			sumA += x[(row * width + column) * 4 + 3];
			sumB += y[(row * width + column) * 4 + 3];
		}
		difference += fabs(sumA - sumB);
	}
	return difference;
}

/* Which of the texts a label shows. */
static NSString *shownText(UILabel *cut, NSArray<NSString *> *candidates)
{
	NSData *shown = pixels(cut);
	NSString *best = nil;
	double least = INFINITY;
	for (NSString *candidate in candidates) {
		double far = distance(shown, pixels(label(candidate, cut.numberOfLines, NSLineBreakByClipping,
		                                          cut.bounds.size.width, cut.bounds.size.height)), cut.bounds.size.width);
		if (far < least) {
			least = far;
			best = candidate;
		}
	}
	return best;
}

/* The number of characters of text after which cut shows an ellipsis, with
 * before in front of them, or NSNotFound when it shows none. */
static NSUInteger tailCut(UILabel *cut, NSString *before, NSString *text)
{
	NSMutableArray *candidates = [NSMutableArray array];
	for (NSUInteger kept = [text length]; kept > 0; kept--) {
		NSString *start = [before stringByAppendingString:[text substringToIndex:kept]];
		[candidates addObject:[start stringByAppendingString:@"\u2026"]];
		[candidates addObject:start];
	}
	NSString *best = shownText(cut, candidates);
	return [best hasSuffix:@"\u2026"] ? [best length] - 1 - [before length] : NSNotFound;
}

static void testTail(void)
{
	NSString *text = @"The quick brown fox jumps over the lazy dog, while seven wizards make toxic brew";
	for (int lines = 0; lines < 3; lines++) {
		NSUInteger kept = tailCut(label(text, lines, NSLineBreakByTruncatingTail, 200, 20), @"", text);
		check(kept != NSNotFound && kept > 15 && kept < 45,
		      [NSString stringWithFormat:@"a box for one line cuts the first line, numberOfLines %d", lines]);
	}
	check(tailCut(label(@"One\ntwo\nthree", 0, NSLineBreakByTruncatingTail, 200, 25), @"", @"One") == 3,
	      @"a paragraph that fits gets an ellipsis when others follow");
	NSString *second = @"second one is long enough to be cut off somewhere here";
	NSString *three = [NSString stringWithFormat:@"First\n%@\nthird", second];
	check(tailCut(label(three, 2, NSLineBreakByTruncatingTail, 200, 36), @"First\n", second) != NSNotFound,
	      @"the second of two lines is cut");
	/* Blanks before the ellipsis are dropped, wherever the cut falls. */
	BOOL found = YES;
	for (int width = 60; width < 90; width++) {
		NSString *spaced = @"a b c d e f g h i j k l m n o p q r s t u v w x y z";
		NSUInteger kept = tailCut(label(spaced, 1, NSLineBreakByTruncatingTail, width, 20), @"", spaced);
		found = found && kept != NSNotFound && kept > 0 && [spaced characterAtIndex:kept - 1] != ' ';
	}
	check(found, @"no blank before the ellipsis");
	check([pixels(label(@"Short", 1, NSLineBreakByTruncatingTail, 200, 20))
	              isEqualToData:pixels(label(@"Short", 1, NSLineBreakByClipping, 200, 20))], @"text that fits is left alone");
}

static void testHeadAndMiddle(void)
{
	NSString *text = @"The quick brown fox jumps over the lazy dog, while seven wizards make toxic brew";
	NSMutableArray *heads = [NSMutableArray array], *middles = [NSMutableArray array];
	for (NSUInteger from = 1; from < [text length]; from++) {
		NSString *end = [text substringFromIndex:from];
		[heads addObject:[@"\u2026" stringByAppendingString:end]];
		for (NSUInteger kept = 8; kept < 24 && kept < from; kept++)
			[middles addObject:[NSString stringWithFormat:@"%@\u2026%@", [text substringToIndex:kept], end]];
	}
	NSString *head = shownText(label(text, 0, NSLineBreakByTruncatingHead, 200, 20), heads);
	check([head length] > 15 && [head length] < 45, @"the head is cut");
	NSString *middle = shownText(label(text, 0, NSLineBreakByTruncatingMiddle, 200, 20), middles);
	NSUInteger dots = [middle rangeOfString:@"\u2026"].location;
	check([middle length] > 20 && [middle length] < 45 && dots > 9 && dots < 20, @"the middle is cut");
	check([pixels(label(@"One\ntwo\nthree", 0, NSLineBreakByTruncatingHead, 200, 25))
	              isEqualToData:pixels(label(@"One", 1, NSLineBreakByClipping, 200, 25))],
	      @"head: a paragraph that fits has no ellipsis");
}

static void testClipping(void)
{
	NSString *text = @"The quick brown fox jumps over the lazy dog";
	NSData *clipped = pixels(label(text, 1, NSLineBreakByClipping, 100, 20));
	check([pixels(label(text, 1, NSLineBreakByWordWrapping, 100, 20)) isEqualToData:clipped],
	      @"one line that breaks between words is clipped");
	check([pixels(label(text, 0, NSLineBreakByClipping, 100, 20)) isEqualToData:clipped], @"clipping in a box for one line");
	check(![pixels(label(text, 0, NSLineBreakByWordWrapping, 100, 20)) isEqualToData:clipped],
	      @"more lines that break between words are not clipped");
}

static void testStyle(void)
{
	NSMutableParagraphStyle *paragraph = [NSMutableParagraphStyle new];
	paragraph.lineBreakMode = NSLineBreakByTruncatingMiddle;
	paragraph.alignment = NSTextAlignmentCenter;
	NSShadow *shadow = [NSShadow new];
	shadow.shadowColor = [UIColor greenColor];
	shadow.shadowOffset = CGSizeMake(2, 3);
	NSDictionary *all = @{ NSFontAttributeName : [UIFont systemFontOfSize:20], NSForegroundColorAttributeName : [UIColor redColor],
	                       NSParagraphStyleAttributeName : paragraph, NSShadowAttributeName : shadow };
	UILabel *l = [UILabel new];
	l.font = [UIFont systemFontOfSize:13];
	l.textAlignment = NSTextAlignmentRight;
	l.attributedText = [[NSAttributedString alloc] initWithString:@"abc def" attributes:all];
	for (int step = 0; step < 3; step++) {
		check(l.font.pointSize == 20 && [l.textColor isEqual:[UIColor redColor]] && l.textAlignment == NSTextAlignmentCenter
		      && l.lineBreakMode == NSLineBreakByTruncatingMiddle && [l.shadowColor isEqual:[UIColor greenColor]]
		      && CGSizeEqualToSize(l.shadowOffset, CGSizeMake(2, 3)),
		      [NSString stringWithFormat:@"the style of the text's start, step %d", step]);
		if (step == 0)
			l.text = @"plain";
		else
			l.attributedText = [[NSAttributedString alloc] initWithString:@"bare"];
	}
	l = [UILabel new];
	l.font = [UIFont systemFontOfSize:13];
	NSMutableAttributedString *late = [[NSMutableAttributedString alloc] initWithString:@"abcdef"];
	[late addAttributes:all range:NSMakeRange(3, 3)];
	l.attributedText = late;
	check(l.font.pointSize == 13 && l.lineBreakMode == NSLineBreakByTruncatingTail && l.textAlignment == NSTextAlignmentNatural
	      && l.shadowColor == nil, @"attributes further on are not taken");
	l = [UILabel new];
	l.attributedText = [[NSAttributedString alloc] initWithString:@"abc"
	                                                   attributes:@{ NSParagraphStyleAttributeName : [NSParagraphStyle new] }];
	check(l.lineBreakMode == NSLineBreakByWordWrapping, @"the default paragraph style wraps");
	l.lineBreakMode = NSLineBreakByTruncatingTail;
	NSParagraphStyle *now = [l.attributedText attribute:NSParagraphStyleAttributeName atIndex:0 effectiveRange:NULL];
	check(now.lineBreakMode == NSLineBreakByTruncatingTail, @"a line break mode set later is applied to the text");
	l = label(@"abc", 1, NSLineBreakByTruncatingTail, 100, 20);
	check([l.attributedText attribute:NSParagraphStyleAttributeName atIndex:0 effectiveRange:NULL] != nil,
	      @"a plain text's attributed form has a paragraph style");
}

int main(void)
{
	@autoreleasepool {
		testTail();
		testHeadAndMiddle();
		testClipping();
		testStyle();
	}
	printf("%d failures\n", failures);
	return failures != 0;
}
