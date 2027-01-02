/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Labels under Auto Layout: a wrapping label gets the height of its text at its
 * width, views asking for two layout passes get both calls, a stack view aligned
 * on baselines pins views without text by their edges, setting what a label
 * already shows does not redraw it, and a button keeps its title label's font.
 * Layout behaviour compared with macOS 26.7.3.
 */
#import <UIKit/UIKit.h>
#include <stdio.h>

#define CHECK(...) do { if (!(__VA_ARGS__)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #__VA_ARGS__); return 1; } } while (0)

@interface TwoPass : UIView
@property (nonatomic) CGFloat width;
@property (nonatomic) int firstCalls, secondCalls;
@end

@implementation TwoPass
- (CGSize)intrinsicContentSize { return self.width > 0 ? CGSizeMake(self.width, 48) : CGSizeMake(400, 24); }
- (BOOL)_needsDoubleUpdateConstraintsPass { return YES; }
- (void)_prepareForFirstIntrinsicContentSizeCalculation { self.firstCalls++; self.width = 0; }
- (void)_prepareForSecondIntrinsicContentSizeCalculationWithLayoutEngineBounds:(CGRect)bounds
{
    self.secondCalls++;
    self.width = bounds.size.width;
}
@end

@interface Sized : UIView
@end
@implementation Sized
- (CGSize)intrinsicContentSize { return CGSizeMake(50, 60); }
@end

static UIStackView *row(UIView *container, NSArray *views, UIStackViewAlignment alignment, CGFloat top)
{
    UIStackView *stack = [[UIStackView alloc] initWithArrangedSubviews:views];
    stack.alignment = alignment;
    stack.spacing = 12;
    stack.translatesAutoresizingMaskIntoConstraints = NO;
    [container addSubview:stack];
    [NSLayoutConstraint activateConstraints:@[
        [stack.leadingAnchor constraintEqualToAnchor:container.leadingAnchor],
        [stack.topAnchor constraintEqualToAnchor:container.topAnchor constant:top],
        [stack.widthAnchor constraintLessThanOrEqualToConstant:250],
    ]];
    [container layoutIfNeeded];
    return stack;
}

static UILabel *number(void)
{
    UILabel *label = [UILabel new];
    label.text = @"1.";
    [label setContentHuggingPriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisHorizontal];
    [label setContentCompressionResistancePriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisHorizontal];
    return label;
}

int main(void)
{
    @autoreleasepool {
        UIView *container = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 400, 600)];

        UILabel *text = [UILabel new];
        text.numberOfLines = 0;
        text.text = @"Open the application on your phone, then tap the menu and the settings in it";
        UIStackView *stack = row(container, @[ number(), text ], UIStackViewAlignmentFirstBaseline, 0);
        CGFloat line = text.font.lineHeight;
        CHECK(text.bounds.size.width < 250);
        CHECK(text.bounds.size.height > 2 * line - 1);
        CHECK(stack.bounds.size.height >= text.bounds.size.height);

        TwoPass *two = [TwoPass new];
        stack = row(container, @[ number(), two ], UIStackViewAlignmentFirstBaseline, 150);
        CHECK(two.firstCalls > 0 && two.secondCalls > 0);
        CHECK(two.bounds.size.height == 48);
        CHECK(two.frame.origin.y == 0);

        Sized *plain = [Sized new];
        UILabel *label = number();
        stack = row(container, @[ plain, label ], UIStackViewAlignmentFirstBaseline, 300);
        CHECK(stack.bounds.size.height == 60);
        CHECK(plain.frame.origin.y == 0 && label.frame.origin.y == 0);
        stack = row(container, @[ number(), [Sized new] ], UIStackViewAlignmentLastBaseline, 400);
        CHECK(stack.bounds.size.height == 60);
        CHECK(CGRectGetMaxY([stack.arrangedSubviews[0] frame]) == 60);

        label = [[UILabel alloc] initWithFrame:CGRectMake(0, 500, 100, 30)];
        label.text = @"same";
        label.textColor = [UIColor redColor];
        [container addSubview:label];
        [label.layer displayIfNeeded];
        CHECK(!label.layer.needsDisplay);
        label.text = @"same";
        label.textColor = [UIColor redColor];
        label.font = label.font;
        label.numberOfLines = label.numberOfLines;
        CHECK(!label.layer.needsDisplay);
        label.text = @"other";
        CHECK(label.layer.needsDisplay);

        UIButton *button = [UIButton buttonWithType:UIButtonTypeSystem];
        CHECK(button.titleLabel.font.pointSize == 18);
        CHECK(button.titleLabel.lineBreakMode == NSLineBreakByTruncatingMiddle);
        UIFont *font = [UIFont boldSystemFontOfSize:13];
        button.titleLabel.font = font;
        [button setTitle:@"title" forState:UIControlStateNormal];
        button.frame = CGRectMake(0, 550, 100, 30);
        [container addSubview:button];
        [button layoutIfNeeded];
        CHECK(button.titleLabel.font.pointSize == 13);

        /* Buttons in a centred stack keep their title on one line, also when it
         * is set after a layout. */
        UIButtonConfiguration *configuration = [UIButtonConfiguration filledButtonConfiguration];
        NSArray *buttons = @[ [UIButton buttonWithType:UIButtonTypeSystem], [UIButton buttonWithType:UIButtonTypeCustom],
            [UIButton buttonWithConfiguration:configuration primaryAction:nil],
            [UIButton buttonWithType:UIButtonTypeSystem], [UIButton buttonWithConfiguration:configuration primaryAction:nil] ];
        [buttons[4] titleLabel].numberOfLines = 2;
        for (int i = 0; i < 3; i++)
            [buttons[i] setTitle:@"Continue" forState:UIControlStateNormal];
        UIStackView *column = [[UIStackView alloc] initWithArrangedSubviews:buttons];
        column.axis = UILayoutConstraintAxisVertical;
        column.alignment = UIStackViewAlignmentCenter;
        column.translatesAutoresizingMaskIntoConstraints = NO;
        [container addSubview:column];
        [NSLayoutConstraint activateConstraints:@[
            [column.topAnchor constraintEqualToAnchor:container.topAnchor],
            [column.leadingAnchor constraintEqualToAnchor:container.leadingAnchor],
            [column.widthAnchor constraintEqualToConstant:300],
        ]];
        [container layoutIfNeeded];
        for (int i = 3; i < 5; i++)
            [buttons[i] setTitle:@"Continue" forState:UIControlStateNormal];
        [container setNeedsLayout];
        [container layoutIfNeeded];
        for (UIButton *one in buttons) {
            [one layoutIfNeeded];
            CHECK(one.titleLabel.bounds.size.width > 0);
            CHECK(one.titleLabel.bounds.size.width + 1 >= [one.titleLabel sizeThatFits:CGSizeMake(1000, 1000)].width);
            CHECK(one.titleLabel.bounds.size.height < 2 * one.titleLabel.font.lineHeight);
            CHECK(one.bounds.size.width >= one.titleLabel.bounds.size.width);
        }
    }
    puts("PASS");
    return 0;
}
