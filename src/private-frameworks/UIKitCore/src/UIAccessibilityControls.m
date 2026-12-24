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
/* What UIKit's own views report when the application sets nothing.  The public
 * documentation says standard controls are accessible; the exact strings (switch
 * "1" and "0", percentages, page positions) are Darling's choices and have not
 * been compared with VoiceOver.  They stay in this file. */
#import "UIAccessibilityPrivate.h"
#import <objc/runtime.h>

static UIAccessibilityTraits disabledTrait(BOOL enabled)
{
	return enabled ? UIAccessibilityTraitNone : UIAccessibilityTraitNotEnabled;
}

static NSString *percent(double fraction)
{
	return [NSString stringWithFormat:@"%d%%", (int)lround(MAX(0, MIN(1, fraction)) * 100)];
}

@implementation UIControl (UIKitAccessibility)
- (BOOL)_uiAXDefaultIsElement { return NO; }
- (UIAccessibilityTraits)_uiAXDefaultTraits
{
	return disabledTrait([self isEnabled]) | ([self isSelected] ? UIAccessibilityTraitSelected : 0);
}
@end

@implementation UILabel (UIKitAccessibility)
- (BOOL)_uiAXDefaultIsElement { return [[self text] length] > 0; }
- (NSString *)_uiAXDefaultLabel { return [self text]; }
- (UIAccessibilityTraits)_uiAXDefaultTraits
{
	return UIAccessibilityTraitStaticText | disabledTrait([self isEnabled]);
}
@end

@implementation UIButton (UIKitAccessibility)
- (BOOL)_uiAXDefaultIsElement { return YES; }
- (NSString *)_uiAXDefaultLabel
{
	return [self currentTitle] ?: [[self currentImage] accessibilityLabel];
}
- (UIAccessibilityTraits)_uiAXDefaultTraits
{
	return UIAccessibilityTraitButton | [super _uiAXDefaultTraits];
}
@end

@implementation UIImageView (UIKitAccessibility)
- (NSString *)_uiAXDefaultLabel { return [[self image] accessibilityLabel]; }
- (UIAccessibilityTraits)_uiAXDefaultTraits { return UIAccessibilityTraitImage; }
@end

@implementation UISwitch (UIKitAccessibility)
- (BOOL)_uiAXDefaultIsElement { return YES; }
- (NSString *)_uiAXDefaultLabel { return [self title]; }
- (NSString *)_uiAXDefaultValue { return [self isOn] ? @"1" : @"0"; }
- (UIAccessibilityTraits)_uiAXDefaultTraits
{
	return UIAccessibilityTraitButton | [super _uiAXDefaultTraits];
}
@end

@implementation UISlider (UIKitAccessibility)
- (BOOL)_uiAXDefaultIsElement { return YES; }
- (NSString *)_uiAXDefaultValue
{
	float range = [self maximumValue] - [self minimumValue];
	return percent(range > 0 ? ([self value] - [self minimumValue]) / range : 0);
}
- (UIAccessibilityTraits)_uiAXDefaultTraits
{
	return UIAccessibilityTraitAdjustable | [super _uiAXDefaultTraits];
}
/* A tenth of the range per step, as a user's change. */
- (void)_uiAXStep:(float)direction
{
	if (![self isEnabled])
		return;
	float old = [self value];
	[self setValue:old + direction * ([self maximumValue] - [self minimumValue]) / 10];
	if ([self value] != old)
		[self sendActionsForControlEvents:UIControlEventValueChanged];
}
- (void)accessibilityIncrement { [self _uiAXStep:1]; }
- (void)accessibilityDecrement { [self _uiAXStep:-1]; }
@end

@implementation UIStepper (UIKitAccessibility)
- (BOOL)_uiAXDefaultIsElement { return YES; }
- (NSString *)_uiAXDefaultValue { return [NSString stringWithFormat:@"%g", [self value]]; }
- (UIAccessibilityTraits)_uiAXDefaultTraits
{
	return UIAccessibilityTraitAdjustable | [super _uiAXDefaultTraits];
}
- (void)_uiAXStep:(double)direction
{
	if (![self isEnabled])
		return;
	double old = [self value];
	double next = old + direction * [self stepValue];
	if ([self wraps] && next > [self maximumValue])
		next = [self minimumValue];
	else if ([self wraps] && next < [self minimumValue])
		next = [self maximumValue];
	[self setValue:next];
	if ([self value] != old)
		[self sendActionsForControlEvents:UIControlEventValueChanged];
}
- (void)accessibilityIncrement { [self _uiAXStep:1]; }
- (void)accessibilityDecrement { [self _uiAXStep:-1]; }
@end

@implementation UIPageControl (UIKitAccessibility)
- (BOOL)_uiAXDefaultIsElement { return YES; }
- (NSString *)_uiAXDefaultValue
{
	return [NSString stringWithFormat:@"page %ld of %ld", (long)[self currentPage] + 1, (long)[self numberOfPages]];
}
- (UIAccessibilityTraits)_uiAXDefaultTraits
{
	return UIAccessibilityTraitAdjustable | [super _uiAXDefaultTraits];
}
- (void)_uiAXStep:(NSInteger)direction
{
	NSInteger old = [self currentPage];
	[self setCurrentPage:old + direction];
	if ([self currentPage] != old)
		[self sendActionsForControlEvents:UIControlEventValueChanged];
}
- (void)accessibilityIncrement { [self _uiAXStep:1]; }
- (void)accessibilityDecrement { [self _uiAXStep:-1]; }
@end

@implementation UIProgressView (UIKitAccessibility)
- (BOOL)_uiAXDefaultIsElement { return YES; }
- (NSString *)_uiAXDefaultValue { return percent([self progress]); }
- (UIAccessibilityTraits)_uiAXDefaultTraits { return UIAccessibilityTraitUpdatesFrequently; }
@end

@implementation UIActivityIndicatorView (UIKitAccessibility)
- (BOOL)_uiAXDefaultIsElement { return [self isAnimating]; }
- (NSString *)_uiAXDefaultLabel { return @"In progress"; }
- (UIAccessibilityTraits)_uiAXDefaultTraits { return UIAccessibilityTraitUpdatesFrequently; }
@end

/* The placeholder names an empty or filled field; secure text is not spoken. */
@implementation UITextField (UIKitAccessibility)
- (BOOL)_uiAXDefaultIsElement { return YES; }
- (NSString *)_uiAXDefaultLabel { return [self placeholder]; }
- (NSString *)_uiAXDefaultValue
{
	NSString *text = [self text];
	if (![self isSecureTextEntry])
		return text;
	return [@"" stringByPaddingToLength:[text length] withString:@"\u2022" startingAtIndex:0];
}
@end

@implementation UISearchTextField (UIKitAccessibility)
- (UIAccessibilityTraits)_uiAXDefaultTraits
{
	return UIAccessibilityTraitSearchField | [super _uiAXDefaultTraits];
}
@end

@implementation UITextView (UIKitAccessibility)
- (BOOL)_uiAXDefaultIsElement { return YES; }
- (NSString *)_uiAXDefaultValue { return [self text]; }
@end

/* A segmented control is a container of one element per segment. */
@interface DarlingUISegmentElement : UIAccessibilityElement
@property (nonatomic) NSUInteger index;
@end

@implementation DarlingUISegmentElement
- (NSString *)_uiAXDefaultLabel
{
	UISegmentedControl *control = [self accessibilityContainer];
	return [control titleForSegmentAtIndex:_index] ?: [[control imageForSegmentAtIndex:_index] accessibilityLabel];
}
- (UIAccessibilityTraits)_uiAXDefaultTraits
{
	UISegmentedControl *control = [self accessibilityContainer];
	UIAccessibilityTraits traits = UIAccessibilityTraitButton
	                               | disabledTrait([control isEnabled] && [control isEnabledForSegmentAtIndex:_index]);
	if ([control selectedSegmentIndex] == (NSInteger)_index)
		traits |= UIAccessibilityTraitSelected;
	return traits;
}
- (CGRect)_uiAXDefaultFrame
{
	UISegmentedControl *control = [self accessibilityContainer];
	if ([control window] == nil || [control numberOfSegments] == 0)
		return CGRectZero;
	CGRect bounds = [control bounds];
	CGFloat width = bounds.size.width / [control numberOfSegments];
	return UIAccessibilityConvertFrameToScreenCoordinates(
		CGRectMake(bounds.origin.x + _index * width, bounds.origin.y, width, bounds.size.height), control);
}
- (BOOL)accessibilityActivate
{
	UISegmentedControl *control = [self accessibilityContainer];
	if (![control isEnabled] || ![control isEnabledForSegmentAtIndex:_index])
		return NO;
	if ([control selectedSegmentIndex] != (NSInteger)_index) {
		[control setSelectedSegmentIndex:(NSInteger)_index];
		[control sendActionsForControlEvents:UIControlEventValueChanged];
	}
	return YES;
}
@end

static char segmentElementsKey;

@implementation UISegmentedControl (UIKitAccessibility)
- (NSArray *)_uiAXDefaultElements
{
	NSMutableArray *elements = objc_getAssociatedObject(self, &segmentElementsKey);
	if (elements == nil) {
		elements = [NSMutableArray array];
		objc_setAssociatedObject(self, &segmentElementsKey, elements, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	NSUInteger count = [self numberOfSegments];
	while ([elements count] > count)
		[elements removeLastObject];
	while ([elements count] < count) {
		DarlingUISegmentElement *element = [[DarlingUISegmentElement alloc] initWithAccessibilityContainer:self];
		element.index = [elements count];
		[elements addObject:element];
	}
	return elements;
}
@end

BOOL _UIKitAccessibilityPerformPress(id element)
{
	if ([element accessibilityActivate])
		return YES;
	/* A control that does not activate itself receives what a tap would send. */
	if (![element isKindOfClass:[UIControl class]] || ![element isEnabled])
		return NO;
	if ([element isKindOfClass:[UISwitch class]]) {
		[element setOn:![element isOn]];
		[element sendActionsForControlEvents:UIControlEventValueChanged];
	} else if ([element isKindOfClass:[UITextField class]]) {
		return [element becomeFirstResponder];
	} else {
		[element sendActionsForControlEvents:UIControlEventTouchUpInside];
		[element sendActionsForControlEvents:UIControlEventPrimaryActionTriggered];
	}
	return YES;
}

/* Images are not rescaled for text sizes yet; the setting is kept. */
#define AX_ADJUSTS(cls) \
	@implementation cls (UIKitAccessibilityImageAdjusting) \
	- (BOOL)adjustsImageSizeForAccessibilityContentSizeCategory \
	{ \
		return [[self _uiAXStoredValueForKey:@"adjustsImage"] boolValue]; \
	} \
	- (void)setAdjustsImageSizeForAccessibilityContentSizeCategory:(BOOL)value \
	{ \
		[self _uiAXStoreValue:@(value) forKey:@"adjustsImage"]; \
	} \
	@end

AX_ADJUSTS(UIImageView)
AX_ADJUSTS(UIButton)
