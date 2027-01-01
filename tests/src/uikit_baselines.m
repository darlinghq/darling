/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

/* Where the first and last baselines of views lie (partly a quirk), as measured on
 * macOS 26.7.3 (Mac Catalyst).  Passes there too. */
#import <UIKit/UIKit.h>

static int failures;

#define CHECK(what, first_, last_) do { \
	CGFloat wantFirst_ = (first_), wantLast_ = (last_); \
	BOOL good_ = fabs(first - wantFirst_) < 0.01 && fabs(last - wantLast_) < 0.01; \
	printf("%s %s: %g and %g", good_ ? "ok  " : "FAIL", what, first, last); \
	if (!good_) printf(", not %g and %g", wantFirst_, wantLast_); \
	printf("\n"); failures += !good_; } while (0)

/* A view with a label in it that it may name for its baselines. */
@interface Holder : UIView
@property (strong) UILabel *label;
@property (strong) UIFont *font;
@property BOOL names;
@end
@implementation Holder
- (UIView *)viewForFirstBaselineLayout { return self.names ? self.label : [super viewForFirstBaselineLayout]; }
- (UIView *)viewForLastBaselineLayout { return self.names ? self.label : [super viewForLastBaselineLayout]; }
@end

/* A label that shows its text in another one. */
@interface Forwarder : UILabel
@property (strong) UILabel *inner;
@end
@implementation Forwarder
- (instancetype)initWithFrame:(CGRect)frame
{
	if ((self = [super initWithFrame:frame])) {
		_inner = [[UILabel alloc] init];
		[self addSubview:_inner];
	}
	return self;
}
- (NSString *)text { return self.inner.text; }
- (void)setText:(NSString *)text { self.inner.text = text; }
- (UIFont *)font { return self.inner.font; }
- (void)setFont:(UIFont *)font { self.inner.font = font; }
- (CGSize)intrinsicContentSize { return self.inner.intrinsicContentSize; }
@end

static CGFloat first, last, height;

/* Places edges of other views on the baselines. */
static void measure(UIView *view, CGFloat fixedHeight, CGFloat width)
{
	UIView *root = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 400, 400)];
	UIView *top = [[UIView alloc] init], *bottom = [[UIView alloc] init];
	for (UIView *each in @[view, top, bottom]) {
		each.translatesAutoresizingMaskIntoConstraints = NO;
		[root addSubview:each];
	}
	[view.topAnchor constraintEqualToAnchor:root.topAnchor constant:100].active = YES;
	[view.leadingAnchor constraintEqualToAnchor:root.leadingAnchor].active = YES;
	if (fixedHeight > 0)
		[view.heightAnchor constraintEqualToConstant:fixedHeight].active = YES;
	if (width > 0)
		[view.widthAnchor constraintEqualToConstant:width].active = YES;
	[top.topAnchor constraintEqualToAnchor:view.firstBaselineAnchor].active = YES;
	[bottom.topAnchor constraintEqualToAnchor:view.lastBaselineAnchor].active = YES;
	[root layoutIfNeeded];
	[root.layer layoutIfNeeded];
	first = top.frame.origin.y - 100;
	last = bottom.frame.origin.y - 100;
	height = view.frame.size.height;
}

static UILabel *label(CGFloat size)
{
	UILabel *label = [[UILabel alloc] init];
	label.text = @"Hxg";
	label.font = [UIFont systemFontOfSize:size];
	return label;
}

static UIStackView *stack(UILayoutConstraintAxis axis, UIView *one, UIView *two)
{
	UIStackView *stack = [[UIStackView alloc] initWithArrangedSubviews:@[one, two]];
	stack.axis = axis;
	return stack;
}

int main(void)
{
	@autoreleasepool {
		static const CGFloat sizes[] = {9, 10, 11, 12, 13, 14, 15, 16, 17, 20, 28, 40};
		char name[60];
		for (int i = 0; i < 12; i++) {
			UILabel *line = label(sizes[i]);
			CGFloat up = round(line.font.ascender);
			measure(line, 0, 0);
			snprintf(name, sizeof(name), "a label of %g points", sizes[i]);
			CHECK(name, up, up);
		}
		CGFloat up = round(label(17).font.ascender), line = label(17).intrinsicContentSize.height, down = line - up;
		measure(label(17), 45, 0);
		CHECK("a higher label", up, 45 - down);
		UILabel *lines = label(17);
		lines.text = @"one\ntwo\nthree";
		lines.numberOfLines = 0;
		measure(lines, 0, 0);
		CHECK("three lines", up, height - down);

		UILabel *empty = label(17);
		empty.text = nil;
		measure(empty, 45, 0);
		CHECK("a label without text", up, 45 - down);
		CGFloat high = round([UIFont systemFontOfSize:28].ascender);
		UILabel *styled = label(12);
		styled.attributedText = [[NSAttributedString alloc] initWithString:@"Hxg"
			attributes:@{ NSFontAttributeName: [UIFont systemFontOfSize:28] }];
		measure(styled, 0, 0);
		CHECK("a label with a styled text", high, high);
		NSMutableAttributedString *mixed = [[NSMutableAttributedString alloc] initWithString:@"HxgHxg"
			attributes:@{ NSFontAttributeName: [UIFont systemFontOfSize:12] }];
		[mixed addAttribute:NSFontAttributeName value:[UIFont systemFontOfSize:28] range:NSMakeRange(3, 3)];
		styled = label(12);
		styled.attributedText = mixed;
		measure(styled, 0, 0);
		CHECK("a label with two fonts", high, high);
		Forwarder *forwarder = [[Forwarder alloc] init];
		forwarder.text = @"Hxg";
		forwarder.font = [UIFont systemFontOfSize:12];
		measure(forwarder, 0, 0);
		CHECK("a label that shows its text in another one", 0, height);

		Holder *holder = [[Holder alloc] init];
		holder.font = [UIFont systemFontOfSize:17];
		measure(holder, 30, 0);
		CHECK("a view with a font", 0, 30);
		holder = [[Holder alloc] init];
		holder.label = label(17);
		holder.label.frame = CGRectMake(0, 4, 50, line);
		[holder addSubview:holder.label];
		measure(holder, 40, 0);
		CHECK("a view with a label", 0, 40);
		holder.names = YES;
		measure(holder, 40, 0);
		CHECK("a view that names its label", 4 + up, 4 + up);

		UITextView *text = [[UITextView alloc] init];
		text.text = @"Hxg";
		text.font = [UIFont systemFontOfSize:17];
		measure(text, 80, 100);
		CHECK("a text view that scrolls", 0, 80);
		text = [[UITextView alloc] init];
		text.text = @"Hxg";
		text.font = [UIFont systemFontOfSize:17];
		text.scrollEnabled = NO;
		measure(text, 80, 100);
		CHECK("one that does not", 8 + up, 80 - 8 - down);

		measure(stack(UILayoutConstraintAxisVertical, label(17), label(13)), 0, 0);
		CHECK("a vertical stack", up, line + round(label(13).font.ascender));
		CGFloat small = round(label(13).font.ascender), large = round(label(28).font.ascender);
		for (UIStackViewAlignment alignment = UIStackViewAlignmentFill; alignment <= UIStackViewAlignmentLastBaseline; alignment++)
			for (int high = 0; high < 2; high++) {
				UILabel *one = label(high ? 28 : 13), *two = label(high ? 13 : 28), *highest = high ? one : two;
				UIStackView *row = stack(UILayoutConstraintAxisHorizontal, one, two);
				row.alignment = alignment;
				measure(row, 0, 0);
				BOOL tops = alignment == UIStackViewAlignmentFill || alignment == UIStackViewAlignmentTop || alignment == UIStackViewAlignmentFirstBaseline;
				BOOL bottoms = alignment == UIStackViewAlignmentFill || alignment == UIStackViewAlignmentBottom || alignment == UIStackViewAlignmentLastBaseline;
				BOOL right = [row viewForFirstBaselineLayout] == (tops ? one : highest) && [row viewForLastBaselineLayout] == (bottoms ? two : highest);
				printf("%s the views of a row, alignment %d, higher view %d\n", right ? "ok  " : "FAIL", (int)alignment, high);
				failures += !right;
			}
		measure(stack(UILayoutConstraintAxisHorizontal, label(13), label(28)), 0, 0);
		CHECK("a horizontal stack", small, large);

		/* A stack that is arranged by baselines follows later changes. */
		UILabel *above = label(17), *below = label(13);
		UIStackView *lined = stack(UILayoutConstraintAxisVertical, above, below);
		UIView *root = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 400, 400)];
		lined.translatesAutoresizingMaskIntoConstraints = NO;
		[root addSubview:lined];
		[lined.leadingAnchor constraintEqualToAnchor:root.leadingAnchor].active = YES;
		[lined.topAnchor constraintEqualToAnchor:root.topAnchor].active = YES;
		[root layoutIfNeeded];
		[root.layer layoutIfNeeded];
		lined.baselineRelativeArrangement = YES;
		lined.spacing = 20;
		[root setNeedsLayout];
		[root layoutIfNeeded];
		[root.layer layoutIfNeeded];
		first = below.frame.origin.y + small - above.frame.origin.y - up;
		[lined setCustomSpacing:30 afterView:above];
		[root setNeedsLayout];
		[root layoutIfNeeded];
		[root.layer layoutIfNeeded];
		last = below.frame.origin.y + small - above.frame.origin.y - up;
		CHECK("distances of baselines", 20, 30);
	}
	printf("%d failures\n", failures);
	return failures != 0;
}
