// ARGS: tests/uikit-nib-fixtures
/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * UINib with tests/uikit-nib-fixtures/Modern.nib (ibtool output for
 * src/Modern.xib): a dynamic text style font, a button configuration, a
 * button menu, accessibility values, stack view settings, a date picker, a
 * text view and constraints with a multiplier, priority and identifier.
 * Needs a display.
 */
#import <UIKit/UIKit.h>
#include <math.h>
#include <stdio.h>

#define CHECK(...) do { if (!(__VA_ARGS__)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #__VA_ARGS__); return 1; } } while (0)

@interface NibModernOwner : NSObject
@property (nonatomic, strong) UIView *view;
@property (nonatomic, strong) UILabel *styled;
@property (nonatomic, strong) UIButton *filled;
@property (nonatomic, strong) UIButton *pull;
@property (nonatomic, strong) UIStackView *stack;
@property (nonatomic, strong) UIDatePicker *picker;
@property (nonatomic, strong) UITextView *textView;
@property (nonatomic, strong) NSLayoutConstraint *halfWidth;
@property (nonatomic, strong) NSLayoutConstraint *soft;
@end
@implementation NibModernOwner
@end

int main(int argc, char **argv)
{
    @autoreleasepool {
        CHECK(argc > 1);
        NSString *path = [[NSString stringWithUTF8String:argv[1]] stringByAppendingPathComponent:@"Modern.nib"];
        NSData *data = [NSData dataWithContentsOfFile:path];
        CHECK(data != nil);
        NibModernOwner *owner = [NibModernOwner new];
        NSArray *top = [[UINib nibWithData:data bundle:nil] instantiateWithOwner:owner options:nil];
        CHECK(top.count == 1 && top[0] == owner.view);

        CHECK([owner.styled.font isEqual:[UIFont preferredFontForTextStyle:UIFontTextStyleHeadline]]);
        CHECK(owner.styled.adjustsFontForContentSizeCategory);
        CHECK([owner.styled.textColor isEqual:[UIColor secondaryLabelColor]]);
        CHECK([owner.styled.accessibilityIdentifier isEqualToString:@"styled-id"]);
        CHECK([owner.styled.accessibilityLabel isEqualToString:@"A label"]);
        CHECK([owner.styled.accessibilityHint isEqualToString:@"A hint"]);
        CHECK(owner.styled.accessibilityTraits & UIAccessibilityTraitHeader);

        UIButtonConfiguration *configuration = owner.filled.configuration;
        CHECK(configuration != nil);
        CHECK([configuration.title isEqualToString:@"Filled"]);
        CHECK(configuration.imagePadding == 6);
        CHECK(configuration.image != nil);
        CHECK(configuration.imagePlacement == NSDirectionalRectEdgeLeading);

        CHECK(owner.pull.showsMenuAsPrimaryAction);
        UIMenu *menu = owner.pull.menu;
        CHECK([menu.title isEqualToString:@"Choices"]);
        CHECK(menu.children.count == 2);
        CHECK([menu.children[0].title isEqualToString:@"First"]);
        CHECK(menu.children[0].image != nil);
        CHECK(((UICommand *)menu.children[1]).attributes == UIMenuElementAttributesDestructive);
        CHECK([[owner.pull titleForState:UIControlStateNormal] isEqualToString:@"Pull down"]);

        CHECK(owner.stack.axis == UILayoutConstraintAxisVertical);
        CHECK(owner.stack.alignment == UIStackViewAlignmentLeading);
        CHECK(owner.stack.distribution == UIStackViewDistributionEqualSpacing);
        CHECK(owner.stack.spacing == 7);
        CHECK(owner.stack.arrangedSubviews.count == 2);
        UILabel *one = owner.stack.arrangedSubviews[0];
        UILabel *two = owner.stack.arrangedSubviews[1];
        CHECK(one.font.pointSize == 15);
        CHECK([two.font.fontName isEqualToString:@"Helvetica-Bold"] && two.font.pointSize == 13);

        CHECK(owner.picker.datePickerMode == UIDatePickerModeDate);
        CHECK(owner.picker.preferredDatePickerStyle == UIDatePickerStyleCompact);

        CHECK([owner.textView.text isEqualToString:@"View text"]);
        CHECK(!owner.textView.editable && !owner.textView.selectable);
        CHECK(owner.textView.textAlignment == NSTextAlignmentRight);
        CHECK(owner.textView.autocapitalizationType == UITextAutocapitalizationTypeWords);
        CHECK(owner.textView.spellCheckingType == UITextSpellCheckingTypeNo);
        CHECK(owner.textView.font.pointSize == 12);

        CHECK([owner.halfWidth.identifier isEqualToString:@"half-width"]);
        CHECK(owner.halfWidth.multiplier == 0.5);
        CHECK(owner.halfWidth.active);
        CHECK(owner.soft.priority == UILayoutPriorityDefaultHigh);
        CHECK(owner.soft.relation == NSLayoutRelationGreaterThanOrEqual);

        owner.view.frame = CGRectMake(0, 0, 400, 600);
        [owner.view setNeedsLayout];
        [owner.view layoutIfNeeded];
        UIView *half = owner.halfWidth.firstItem;
        CHECK(half.hidden && fabs(half.alpha - 0.5) < 0.01 && half.clipsToBounds);
        CHECK([half.tintColor isEqual:[UIColor systemGreenColor]]);
        CHECK(fabs(half.frame.size.width - 200) < 0.5);
        CHECK(fabs(half.frame.size.height - 40) < 0.5);
        CHECK(fabs(CGRectGetMaxY(half.frame) - 590) < 0.5);
        CHECK(fabs(owner.styled.frame.origin.x - 20) < 0.5);
        printf("PASS\n");
        return 0;
    }
}
