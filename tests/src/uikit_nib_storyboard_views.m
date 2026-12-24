// ARGS: tests/uikit-nib-fixtures
/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * UINib: instantiating tests/uikit-nib-fixtures/Views.nib (ibtool output for
 * src/Views.xib, see the README there) connects the File's Owner outlets, an
 * outlet collection and the control and gesture actions, applies the user
 * defined runtime attributes, decodes the standard views with their
 * Interface Builder values and sends awakeFromNib; the placeholders are not
 * returned.  The same nib compiled as a nib directory (Views-ios12.nib)
 * loads too.  Needs a display.
 */
#import <UIKit/UIKit.h>
#include <stdio.h>

#define CHECK(...) do { if (!(__VA_ARGS__)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #__VA_ARGS__); return 1; } } while (0)

static NSMutableArray *sAwoken;

@interface NibShared : NSObject
@property (nonatomic, copy) NSString *externalName;
@end
@implementation NibShared
@end

@interface NibOwner : NSObject
@property (nonatomic, strong) UIView *view;
@property (nonatomic, weak) UILabel *label;
@property (nonatomic, weak) UIButton *button;
@property (nonatomic, strong) id helper;
@property (nonatomic, weak) UIView *custom;
@property (nonatomic, weak) NSLayoutConstraint *widthConstraint;
@property (nonatomic, strong) UITapGestureRecognizer *tap;
@property (nonatomic, strong) NibShared *external;
@property (nonatomic, strong) NSArray *controls;
@property (nonatomic) BOOL awoken;
@property (nonatomic, strong) NSMutableArray *calls;
@end
@implementation NibOwner
- (instancetype)init
{
    if ((self = [super init]))
        _calls = [NSMutableArray array];
    return self;
}
- (IBAction)press:(id)sender { [self.calls addObject:@"press"]; }
- (IBAction)pressDown:(id)sender { [self.calls addObject:@"pressDown"]; }
- (IBAction)changed:(id)sender { [self.calls addObject:@"changed"]; }
- (IBAction)tapped:(id)sender { [self.calls addObject:@"tapped"]; }
- (void)awakeFromNib { self.awoken = YES; }
@end

@interface NibHelper : NSObject
@property (nonatomic, weak) id owner;
@property (nonatomic, weak) UILabel *label;
@end
@implementation NibHelper
- (void)awakeFromNib { [sAwoken addObject:@"helper"]; }
@end

@interface NibCustomView : UIView
@property (nonatomic, weak) id owner;
@property (nonatomic, copy) NSString *title;
@property (nonatomic) NSInteger count;
@property (nonatomic) double ratio;
@property (nonatomic) BOOL flag;
@property (nonatomic, strong) UIColor *tint2;
@property (nonatomic) CGPoint anchor;
@property (nonatomic) CGSize extent;
@property (nonatomic) CGRect box;
@property (nonatomic) NSRange span;
@property (nonatomic, copy) NSString *localized;
@property (nonatomic, strong) id nothing;
@property (nonatomic) BOOL decodedWithCoder;
@end
@implementation NibCustomView
- (instancetype)initWithCoder:(NSCoder *)coder
{
    if ((self = [super initWithCoder:coder])) {
        _decodedWithCoder = YES;
        _nothing = @"set before the nil attribute";
    }
    return self;
}
- (void)awakeFromNib
{
    [super awakeFromNib];
    [sAwoken addObject:@"custom"];
}
@end


static int CheckViews(UINib *nib, BOOL full)
{
    sAwoken = [NSMutableArray array];
    CHECK(nib != nil);

    NibOwner *owner = [[NibOwner alloc] init];
    NibShared *shared = [[NibShared alloc] init];
    NSArray *top = [nib instantiateWithOwner:owner
                                     options:@{ UINibExternalObjects : @{ @"IBExternalObjectPlaceholder" : shared } }];

    /* Top level: the view, the tap recognizer and the custom object, without
     * the placeholders. */
    CHECK([top count] == 3);
    CHECK([top containsObject:owner.view] && [top containsObject:owner.tap] && [top containsObject:owner.helper]);
    CHECK(![top containsObject:owner] && ![top containsObject:shared]);

    /* Outlets, the external object and its runtime attribute. */
    CHECK([owner.view isKindOfClass:[UIView class]] && owner.label.superview == owner.view);
    CHECK(owner.external == shared && [shared.externalName isEqual:@"ExternalOne"]);
    CHECK([owner.helper isKindOfClass:[NibHelper class]] && [owner.helper owner] == owner && [owner.helper label] == owner.label);
    CHECK(owner.widthConstraint.constant == 120 && owner.widthConstraint.firstItem == owner.button);
    CHECK([owner.controls count] == 3);
    CHECK([owner.controls[0] isKindOfClass:[UISwitch class]] && [owner.controls[1] isKindOfClass:[UISlider class]] &&
          [owner.controls[2] isKindOfClass:[UIStepper class]]);

    /* awakeFromNib reaches the nib's objects, not the owner. */
    CHECK(!owner.awoken);
    CHECK([sAwoken containsObject:@"helper"] && [sAwoken containsObject:@"custom"]);

    /* Actions: control events by mask, the first responder as a nil target,
     * the gesture recognizer's target. */
    [owner.button sendActionsForControlEvents:UIControlEventTouchUpInside];
    [owner.button sendActionsForControlEvents:UIControlEventTouchDown];
    [owner.controls[0] sendActionsForControlEvents:UIControlEventValueChanged];
    CHECK([owner.calls isEqualToArray:@[ @"press", @"pressDown", @"changed" ]]);
    CHECK([owner.button.allTargets containsObject:owner]);
    CHECK((owner.button.allControlEvents & (UIControlEventTouchUpInside | UIControlEventTouchDown | UIControlEventTouchUpOutside)) ==
          (UIControlEventTouchUpInside | UIControlEventTouchDown | UIControlEventTouchUpOutside));
    CHECK(owner.tap.numberOfTapsRequired == 2);

    /* Runtime attributes of every type, applied after the outlets. */
    NibCustomView *custom = (NibCustomView *)owner.custom;
    CHECK([custom isKindOfClass:[NibCustomView class]] && custom.decodedWithCoder && custom.owner == owner);
    CHECK([custom.title isEqual:@"custom title"] && custom.count == 42 && custom.ratio == 1.5 && custom.flag);
    CGFloat r = -1, g = -1, b = -1, a = -1;
    CHECK([custom.tint2 getRed:&r green:&g blue:&b alpha:&a] && r == 0 && g == 1 && b == 0 && a == 1);
    CHECK(CGPointEqualToPoint(custom.anchor, CGPointMake(3, 4)) && CGSizeEqualToSize(custom.extent, CGSizeMake(5, 6)));
    CHECK(CGRectEqualToRect(custom.box, CGRectMake(1, 2, 3, 4)) && custom.span.location == 7 && custom.span.length == 8);
    CHECK([custom.localized isEqual:@"Localized value"] && custom.nothing == nil);
    CHECK(custom.layer.cornerRadius == 8);
    CHECK(custom.hidden && custom.alpha == 0.5 && custom.tag == 20);
    CHECK([custom.gestureRecognizers containsObject:owner.tap]);

    if (!full)
        return 0;

    /* View values. */
    UILabel *label = owner.label;
    CHECK([label.text isEqual:@"Hello nib"] && label.textAlignment == NSTextAlignmentCenter && label.numberOfLines == 2);
    CHECK(label.tag == 11 && !label.userInteractionEnabled && !label.translatesAutoresizingMaskIntoConstraints);
    CHECK([[owner.button titleForState:UIControlStateNormal] isEqual:@"Press me"]);
    CHECK([[owner.button titleForState:UIControlStateHighlighted] isEqual:@"Pressed"]);
    /* A system button keeps its type, so its title is not the white of a
     * custom button (macOS 27.3: type 1, a dynamic title color). */
    CHECK(owner.button.buttonType == UIButtonTypeSystem);
    CHECK(![[owner.button titleColorForState:UIControlStateNormal] isEqual:[UIColor colorWithWhite:1 alpha:1]]);
    UISwitch *sw = owner.controls[0];
    UISlider *slider = owner.controls[1];
    UIStepper *stepper = owner.controls[2];
    CHECK(sw.on && sw.tag == 13);
    CHECK(slider.value == 0.25f && slider.minimumValue == -1 && slider.maximumValue == 3 && !slider.continuous);
    CHECK(stepper.value == 5 && stepper.minimumValue == 1 && stepper.maximumValue == 10 && stepper.stepValue == 0.5);
    CHECK(stepper.wraps && !stepper.autorepeat);

    UISegmentedControl *segments = nil;
    UITextField *field = nil;
    UIImageView *image = nil;
    UIProgressView *progress = nil;
    UIActivityIndicatorView *spinner = nil;
    UITextView *text = nil;
    UIStackView *stack = nil;
    UIScrollView *scroll = nil;
    UIPageControl *pages = nil;
    UIDatePicker *date = nil;
    for (UIView *view in owner.view.subviews) {
        if ([view isKindOfClass:[UISegmentedControl class]]) segments = (id)view;
        else if ([view isKindOfClass:[UITextField class]]) field = (id)view;
        else if ([view isKindOfClass:[UIImageView class]]) image = (id)view;
        else if ([view isKindOfClass:[UIProgressView class]]) progress = (id)view;
        else if ([view isKindOfClass:[UIActivityIndicatorView class]]) spinner = (id)view;
        else if ([view isKindOfClass:[UITextView class]]) text = (id)view;
        else if ([view isKindOfClass:[UIStackView class]]) stack = (id)view;
        else if ([view isKindOfClass:[UIScrollView class]]) scroll = (id)view;
        else if ([view isKindOfClass:[UIPageControl class]]) pages = (id)view;
        else if ([view isKindOfClass:[UIDatePicker class]]) date = (id)view;
    }
    CHECK(segments.numberOfSegments == 3 && segments.selectedSegmentIndex == 1);
    CHECK([[segments titleForSegmentAtIndex:2] isEqual:@"Three"]);
    CHECK([field.text isEqual:@"field text"] && [field.placeholder isEqual:@"Type here"]);
    CHECK(field.clearButtonMode == UITextFieldViewModeWhileEditing && field.keyboardType == UIKeyboardTypeEmailAddress);
    CHECK(field.returnKeyType == UIReturnKeyDone && field.secureTextEntry);
    CHECK(field.autocorrectionType == UITextAutocorrectionTypeNo && field.font.pointSize == 14);
    CHECK(image.image != nil && image.contentMode == UIViewContentModeScaleAspectFit);
    CHECK(progress.progress == 0.75f);
    CHECK(!spinner.hidesWhenStopped && spinner.isAnimating);
    CHECK([text.text isEqual:@"Text view text"]);
    CHECK(stack.axis == UILayoutConstraintAxisVertical && stack.distribution == UIStackViewDistributionFillEqually);
    CHECK(stack.alignment == UIStackViewAlignmentCenter && stack.spacing == 8 && [stack.arrangedSubviews count] == 2);
    CHECK(!scroll.bounces && scroll.pagingEnabled && !scroll.showsHorizontalScrollIndicator);
    CHECK(scroll.minimumZoomScale == 0.5 && scroll.maximumZoomScale == 4);
    CHECK(pages.numberOfPages == 4 && pages.currentPage == 2);
    /* ibtool 27.3 writes UIMinuteInterval 0 for this picker, which macOS 27.3 reads as the default interval of one
     * minute (checked by loading Views.nib there). */
    CHECK(date.datePickerMode == UIDatePickerModeDate && date.minuteInterval == 1);

    /* Geometry and constraints. */
    CHECK(CGRectEqualToRect(sw.frame, CGRectMake(20, 120, 51, 31)));
    /* Nine of the ten constraints of the source are archived on the root view; ibtool moves the aspect ratio
     * constraint, whose items are both the custom view, onto that view, as macOS 27.3 shows for this nib. */
    CHECK([owner.view.constraints count] >= 9);
    CHECK([owner.custom.constraints count] >= 1);
    BOOL safeArea = NO;
    for (NSLayoutConstraint *constraint in owner.view.constraints)
        if (constraint.firstItem == owner.view.safeAreaLayoutGuide || constraint.secondItem == owner.view.safeAreaLayoutGuide)
            safeArea = YES;
    CHECK(safeArea);
    return 0;
}

int main(int argc, char **argv)
{
    @autoreleasepool {
        NSString *dir = argc > 1 ? @(argv[1]) : @"tests/uikit-nib-fixtures";
        NSBundle *bundle = [NSBundle bundleWithPath:dir];
        NSData *data = [NSData dataWithContentsOfFile:[dir stringByAppendingPathComponent:@"Views.nib"]];
        int failed = CheckViews([UINib nibWithData:data bundle:bundle], YES);
        if (failed)
            return failed;
        failed = CheckViews([UINib nibWithNibName:@"Views" bundle:bundle], NO);
        if (failed)
            return failed;
        failed = CheckViews([UINib nibWithNibName:@"Views-ios12" bundle:bundle], NO);
        if (failed)
            return failed;

        /* A missing external object is an error. */
        UINib *nib = [UINib nibWithData:data bundle:bundle];
        BOOL raised = NO;
        @try {
            [nib instantiateWithOwner:[[NibOwner alloc] init] options:nil];
        } @catch (NSException *exception) {
            raised = YES;
        }
        CHECK(raised);

        /* A nib that does not exist raises when instantiated. */
        raised = NO;
        @try {
            [[UINib nibWithNibName:@"NoSuchNib" bundle:bundle] instantiateWithOwner:nil options:nil];
        } @catch (NSException *exception) {
            raised = [[exception name] isEqual:NSInternalInconsistencyException];
        }
        CHECK(raised);
        puts("PASS UIKit nib loading: outlets, actions, runtime attributes, view values");
    }
    return 0;
}
