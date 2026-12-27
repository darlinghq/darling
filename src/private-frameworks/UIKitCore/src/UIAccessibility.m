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
/* The informal accessibility protocol on every object, the status functions
 * and notifications.  Values are kept per object; a class supplies defaults for
 * what nothing has set (UIAccessibilityControls.m). */
#import "UIAccessibilityPrivate.h"
#import <UIKitMacHelper/UIMHAccessibility.h>
#import <objc/runtime.h>

static char storageKey;

@implementation NSObject (UIKitAccessibilityDefaults)

- (id)_uiAXStoredValueForKey:(NSString *)key
{
	return [objc_getAssociatedObject(self, &storageKey) objectForKey:key];
}

- (void)_uiAXStoreValue:(id)value forKey:(NSString *)key
{
	NSMutableDictionary *values = objc_getAssociatedObject(self, &storageKey);
	if (values == nil) {
		if (value == nil)
			return;
		values = [NSMutableDictionary dictionary];
		objc_setAssociatedObject(self, &storageKey, values, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	if (value != nil)
		values[key] = value;
	else
		[values removeObjectForKey:key];
}

- (BOOL)_uiAXDefaultIsElement { return NO; }
- (NSString *)_uiAXDefaultLabel { return nil; }
- (NSString *)_uiAXDefaultValue { return nil; }
- (UIAccessibilityTraits)_uiAXDefaultTraits { return UIAccessibilityTraitNone; }
- (CGRect)_uiAXDefaultFrame { return CGRectZero; }
- (NSArray *)_uiAXDefaultElements { return nil; }

- (NSArray *)_uiAXContainedElements
{
	NSArray *elements = [self accessibilityElements];
	if (elements != nil)
		return elements;
	NSInteger count = [self accessibilityElementCount];
	if (count > 0 && count != NSNotFound) {
		NSMutableArray *result = [NSMutableArray array];
		for (NSInteger i = 0; i < count; i++) {
			id element = [self accessibilityElementAtIndex:i];
			if (element != nil)
				[result addObject:element];
		}
		return result;
	}
	return [self _uiAXDefaultElements];
}

@end

/* A property kept in the storage dictionary. */
#define AX_OBJECT(type, getter, setter, key) \
	- (type)getter { return [self _uiAXStoredValueForKey:key]; } \
	- (void)setter:(type)value { [self _uiAXStoreValue:value forKey:key]; }
#define AX_COPY(type, getter, setter, key) \
	- (type)getter { return [self _uiAXStoredValueForKey:key]; } \
	- (void)setter:(type)value { [self _uiAXStoreValue:[value copy] forKey:key]; }
#define AX_BLOCK(type, getter, setter) \
	- (type)getter { return [self _uiAXStoredValueForKey:@#getter]; } \
	- (void)setter:(type)value { [self _uiAXStoreValue:[value copy] forKey:@#getter]; }
#define AX_BOOL(block, getter, setter, key) \
	- (BOOL)getter { \
		AXBoolReturnBlock b = [self block]; \
		return b != nil ? b() : [[self _uiAXStoredValueForKey:key] boolValue]; \
	} \
	- (void)setter:(BOOL)value { [self _uiAXStoreValue:@(value) forKey:key]; }
#define AX_SCALAR(type, getter, setter, key) \
	- (type)getter { return (type)[[self _uiAXStoredValueForKey:key] integerValue]; } \
	- (void)setter:(type)value { [self _uiAXStoreValue:@((NSInteger)value) forKey:key]; }

/* A string and its attributed form: whichever was set last counts. */
#define AX_STRINGS(name, Name, fallback) \
	- (NSString *)accessibility##Name \
	{ \
		AXStringReturnBlock b = [self accessibility##Name##Block]; \
		if (b != nil) \
			return b(); \
		return [self _uiAXStoredValueForKey:@#name] \
		       ?: [[self _uiAXStoredValueForKey:@#name "A"] string] ?: fallback; \
	} \
	- (void)setAccessibility##Name:(NSString *)value \
	{ \
		[self _uiAXStoreValue:[value copy] forKey:@#name]; \
		[self _uiAXStoreValue:nil forKey:@#name "A"]; \
	} \
	- (NSAttributedString *)accessibilityAttributed##Name \
	{ \
		AXAttributedStringReturnBlock b = [self accessibilityAttributed##Name##Block]; \
		if (b != nil) \
			return b(); \
		NSAttributedString *set = [self _uiAXStoredValueForKey:@#name "A"]; \
		if (set != nil) \
			return set; \
		NSString *plain = [self accessibility##Name]; \
		return plain != nil ? [[NSAttributedString alloc] initWithString:plain] : nil; \
	} \
	- (void)setAccessibilityAttributed##Name:(NSAttributedString *)value \
	{ \
		[self _uiAXStoreValue:[value copy] forKey:@#name "A"]; \
		[self _uiAXStoreValue:nil forKey:@#name]; \
	}

@implementation NSObject (UIAccessibility)

AX_STRINGS(label, Label, [self _uiAXDefaultLabel])
AX_STRINGS(hint, Hint, nil)
AX_STRINGS(value, Value, [self _uiAXDefaultValue])

AX_BLOCK(AXBoolReturnBlock, isAccessibilityElementBlock, setIsAccessibilityElementBlock)
AX_BLOCK(AXStringReturnBlock, accessibilityLabelBlock, setAccessibilityLabelBlock)
AX_BLOCK(AXStringReturnBlock, accessibilityValueBlock, setAccessibilityValueBlock)
AX_BLOCK(AXStringReturnBlock, accessibilityHintBlock, setAccessibilityHintBlock)
AX_BLOCK(AXTraitsReturnBlock, accessibilityTraitsBlock, setAccessibilityTraitsBlock)
AX_BLOCK(AXStringReturnBlock, accessibilityIdentifierBlock, setAccessibilityIdentifierBlock)
AX_BLOCK(AXAttributedStringReturnBlock, accessibilityAttributedLabelBlock, setAccessibilityAttributedLabelBlock)
AX_BLOCK(AXAttributedStringReturnBlock, accessibilityAttributedHintBlock, setAccessibilityAttributedHintBlock)
AX_BLOCK(AXAttributedStringReturnBlock, accessibilityAttributedValueBlock, setAccessibilityAttributedValueBlock)
AX_BLOCK(AXStringReturnBlock, accessibilityLanguageBlock, setAccessibilityLanguageBlock)
AX_BLOCK(AXTextualContextReturnBlock, accessibilityTextualContextBlock, setAccessibilityTextualContextBlock)
AX_BLOCK(AXStringArrayReturnBlock, accessibilityUserInputLabelsBlock, setAccessibilityUserInputLabelsBlock)
AX_BLOCK(AXAttributedStringArrayReturnBlock, accessibilityAttributedUserInputLabelsBlock, setAccessibilityAttributedUserInputLabelsBlock)
AX_BLOCK(AXBoolReturnBlock, accessibilityElementsHiddenBlock, setAccessibilityElementsHiddenBlock)
AX_BLOCK(AXBoolReturnBlock, accessibilityRespondsToUserInteractionBlock, setAccessibilityRespondsToUserInteractionBlock)
AX_BLOCK(AXBoolReturnBlock, accessibilityViewIsModalBlock, setAccessibilityViewIsModalBlock)
AX_BLOCK(AXBoolReturnBlock, accessibilityShouldGroupAccessibilityChildrenBlock, setAccessibilityShouldGroupAccessibilityChildrenBlock)
AX_BLOCK(AXArrayReturnBlock, accessibilityElementsBlock, setAccessibilityElementsBlock)
AX_BLOCK(AXArrayReturnBlock, automationElementsBlock, setAutomationElementsBlock)
AX_BLOCK(AXContainerTypeReturnBlock, accessibilityContainerTypeBlock, setAccessibilityContainerTypeBlock)
AX_BLOCK(AXPointReturnBlock, accessibilityActivationPointBlock, setAccessibilityActivationPointBlock)
AX_BLOCK(AXRectReturnBlock, accessibilityFrameBlock, setAccessibilityFrameBlock)
AX_BLOCK(AXNavigationStyleReturnBlock, accessibilityNavigationStyleBlock, setAccessibilityNavigationStyleBlock)
AX_BLOCK(AXPathReturnBlock, accessibilityPathBlock, setAccessibilityPathBlock)
AX_BLOCK(UIAccessibilityExpandedStatus (^)(void), accessibilityExpandedStatusBlock, setAccessibilityExpandedStatusBlock)
AX_BLOCK(AXBoolReturnBlock, accessibilityActivateBlock, setAccessibilityActivateBlock)
AX_BLOCK(AXVoidReturnBlock, accessibilityIncrementBlock, setAccessibilityIncrementBlock)
AX_BLOCK(AXVoidReturnBlock, accessibilityDecrementBlock, setAccessibilityDecrementBlock)
AX_BLOCK(AXBoolReturnBlock, accessibilityPerformEscapeBlock, setAccessibilityPerformEscapeBlock)
AX_BLOCK(AXBoolReturnBlock, accessibilityMagicTapBlock, setAccessibilityMagicTapBlock)
AX_BLOCK(AXCustomActionsReturnBlock, accessibilityCustomActionsBlock, setAccessibilityCustomActionsBlock)

AX_BOOL(accessibilityElementsHiddenBlock, accessibilityElementsHidden, setAccessibilityElementsHidden, @"hidden")
AX_BOOL(accessibilityViewIsModalBlock, accessibilityViewIsModal, setAccessibilityViewIsModal, @"modal")
AX_BOOL(accessibilityShouldGroupAccessibilityChildrenBlock, shouldGroupAccessibilityChildren, setShouldGroupAccessibilityChildren, @"group")
AX_BOOL(accessibilityRespondsToUserInteractionBlock, accessibilityRespondsToUserInteraction, setAccessibilityRespondsToUserInteraction, @"responds")
AX_OBJECT(NSString *, accessibilityIdentifierStored, setAccessibilityIdentifierStored, @"identifier")
AX_SCALAR(UIAccessibilityDirectTouchOptions, accessibilityDirectTouchOptions, setAccessibilityDirectTouchOptions, @"touch")

- (BOOL)isAccessibilityElement
{
	AXBoolReturnBlock b = [self isAccessibilityElementBlock];
	if (b != nil)
		return b();
	NSNumber *set = [self _uiAXStoredValueForKey:@"element"];
	return set != nil ? [set boolValue] : [self _uiAXDefaultIsElement];
}

- (void)setIsAccessibilityElement:(BOOL)value
{
	[self _uiAXStoreValue:@(value) forKey:@"element"];
}

- (NSString *)accessibilityIdentifier
{
	AXStringReturnBlock b = [self accessibilityIdentifierBlock];
	return b != nil ? b() : [self accessibilityIdentifierStored];
}

- (void)setAccessibilityIdentifier:(NSString *)value
{
	[self setAccessibilityIdentifierStored:[value copy]];
}

- (UIAccessibilityTraits)accessibilityTraits
{
	AXTraitsReturnBlock b = [self accessibilityTraitsBlock];
	if (b != nil)
		return b();
	NSNumber *set = [self _uiAXStoredValueForKey:@"traits"];
	return set != nil ? [set unsignedLongLongValue] : [self _uiAXDefaultTraits];
}

- (void)setAccessibilityTraits:(UIAccessibilityTraits)traits
{
	[self _uiAXStoreValue:@(traits) forKey:@"traits"];
}

- (CGRect)accessibilityFrame
{
	AXRectReturnBlock b = [self accessibilityFrameBlock];
	if (b != nil)
		return b();
	NSData *set = [self _uiAXStoredValueForKey:@"frame"];
	if (set == nil)
		return [self _uiAXDefaultFrame];
	CGRect frame;
	[set getBytes:&frame length:sizeof(frame)];
	return frame;
}

- (void)setAccessibilityFrame:(CGRect)frame
{
	[self _uiAXStoreValue:[NSData dataWithBytes:&frame length:sizeof(frame)] forKey:@"frame"];
}

/* The middle of the frame unless one was set. */
- (CGPoint)accessibilityActivationPoint
{
	AXPointReturnBlock b = [self accessibilityActivationPointBlock];
	if (b != nil)
		return b();
	NSData *set = [self _uiAXStoredValueForKey:@"point"];
	if (set != nil) {
		CGPoint point;
		[set getBytes:&point length:sizeof(point)];
		return point;
	}
	CGRect frame = [self accessibilityFrame];
	if (CGRectIsEmpty(frame))
		return CGPointZero;
	return CGPointMake(CGRectGetMidX(frame), CGRectGetMidY(frame));
}

- (void)setAccessibilityActivationPoint:(CGPoint)point
{
	[self _uiAXStoreValue:[NSData dataWithBytes:&point length:sizeof(point)] forKey:@"point"];
}

- (UIBezierPath *)accessibilityPath
{
	AXPathReturnBlock b = [self accessibilityPathBlock];
	return b != nil ? b() : [self _uiAXStoredValueForKey:@"path"];
}

- (void)setAccessibilityPath:(UIBezierPath *)path
{
	[self _uiAXStoreValue:[path copy] forKey:@"path"];
}

- (NSString *)accessibilityLanguage
{
	AXStringReturnBlock b = [self accessibilityLanguageBlock];
	return b != nil ? b() : [self _uiAXStoredValueForKey:@"language"];
}

- (void)setAccessibilityLanguage:(NSString *)language
{
	[self _uiAXStoreValue:[language copy] forKey:@"language"];
}

- (UIAccessibilityNavigationStyle)accessibilityNavigationStyle
{
	AXNavigationStyleReturnBlock b = [self accessibilityNavigationStyleBlock];
	return b != nil ? b() : [[self _uiAXStoredValueForKey:@"navigation"] integerValue];
}

- (void)setAccessibilityNavigationStyle:(UIAccessibilityNavigationStyle)style
{
	[self _uiAXStoreValue:@(style) forKey:@"navigation"];
}

- (NSArray<NSString *> *)accessibilityUserInputLabels
{
	AXStringArrayReturnBlock b = [self accessibilityUserInputLabelsBlock];
	NSArray *labels = b != nil ? b() : [self _uiAXStoredValueForKey:@"input"];
	return labels ?: @[];
}

- (void)setAccessibilityUserInputLabels:(NSArray<NSString *> *)labels
{
	[self _uiAXStoreValue:[labels copy] forKey:@"input"];
}

- (NSArray<NSAttributedString *> *)accessibilityAttributedUserInputLabels
{
	AXAttributedStringArrayReturnBlock b = [self accessibilityAttributedUserInputLabelsBlock];
	NSArray *labels = b != nil ? b() : [self _uiAXStoredValueForKey:@"inputA"];
	if (labels != nil)
		return labels;
	NSMutableArray *result = [NSMutableArray array];
	for (NSString *label in [self accessibilityUserInputLabels])
		[result addObject:[[NSAttributedString alloc] initWithString:label]];
	return result;
}

- (void)setAccessibilityAttributedUserInputLabels:(NSArray<NSAttributedString *> *)labels
{
	[self _uiAXStoreValue:[labels copy] forKey:@"inputA"];
}

- (UIAccessibilityTextualContext)accessibilityTextualContext
{
	AXTextualContextReturnBlock b = [self accessibilityTextualContextBlock];
	return b != nil ? b() : [self _uiAXStoredValueForKey:@"context"];
}

- (void)setAccessibilityTextualContext:(UIAccessibilityTextualContext)context
{
	[self _uiAXStoreValue:[context copy] forKey:@"context"];
}

- (UIAccessibilityExpandedStatus)accessibilityExpandedStatus
{
	UIAccessibilityExpandedStatus (^b)(void) = [self accessibilityExpandedStatusBlock];
	return b != nil ? b() : [[self _uiAXStoredValueForKey:@"expanded"] integerValue];
}

- (void)setAccessibilityExpandedStatus:(UIAccessibilityExpandedStatus)status
{
	[self _uiAXStoreValue:@(status) forKey:@"expanded"];
}

@end

@implementation NSObject (UIAccessibilityContainer)

- (NSInteger)accessibilityElementCount { return 0; }
- (id)accessibilityElementAtIndex:(NSInteger)index { return nil; }

- (NSInteger)indexOfAccessibilityElement:(id)element
{
	NSInteger count = [self accessibilityElementCount];
	if (count != NSNotFound)
		for (NSInteger i = 0; i < count; i++)
			if ([self accessibilityElementAtIndex:i] == element)
				return i;
	return NSNotFound;
}

- (NSArray *)accessibilityElements
{
	AXArrayReturnBlock b = [self accessibilityElementsBlock];
	return b != nil ? b() : [self _uiAXStoredValueForKey:@"elements"];
}

- (void)setAccessibilityElements:(NSArray *)elements
{
	[self _uiAXStoreValue:elements forKey:@"elements"];
}

- (UIAccessibilityContainerType)accessibilityContainerType
{
	AXContainerTypeReturnBlock b = [self accessibilityContainerTypeBlock];
	return b != nil ? b() : [[self _uiAXStoredValueForKey:@"container"] integerValue];
}

- (void)setAccessibilityContainerType:(UIAccessibilityContainerType)type
{
	[self _uiAXStoreValue:@(type) forKey:@"container"];
}

- (NSArray *)automationElements
{
	AXArrayReturnBlock b = [self automationElementsBlock];
	return b != nil ? b() : [self _uiAXStoredValueForKey:@"automation"];
}

- (void)setAutomationElements:(NSArray *)elements
{
	[self _uiAXStoreValue:elements forKey:@"automation"];
}

@end

#pragma mark - Focus and actions

/* Keyed by assistive technology identifier; weak values. */
static NSMapTable *focused;

void _UIKitAccessibilitySetFocusedElement(id element, NSString *technology)
{
	if (focused == nil)
		focused = [NSMapTable strongToWeakObjectsMapTable];
	id previous = [focused objectForKey:technology];
	if (previous == element)
		return;
	if (element != nil)
		[focused setObject:element forKey:technology];
	else
		[focused removeObjectForKey:technology];
	[previous accessibilityElementDidLoseFocus];
	[element accessibilityElementDidBecomeFocused];
	NSMutableDictionary *info = [NSMutableDictionary dictionaryWithObject:technology forKey:UIAccessibilityAssistiveTechnologyKey];
	info[UIAccessibilityFocusedElementKey] = element;
	info[UIAccessibilityUnfocusedElementKey] = previous;
	[[NSNotificationCenter defaultCenter] postNotificationName:UIAccessibilityElementFocusedNotification
	                                                    object:nil userInfo:info];
}

id UIAccessibilityFocusedElement(UIAccessibilityAssistiveTechnologyIdentifier technology)
{
	if (technology != nil)
		return [focused objectForKey:technology];
	for (NSString *key in focused)
		return [focused objectForKey:key];
	return nil;
}

@implementation NSObject (UIAccessibilityFocus)

- (void)accessibilityElementDidBecomeFocused {}
- (void)accessibilityElementDidLoseFocus {}

- (BOOL)accessibilityElementIsFocused
{
	return [[self accessibilityAssistiveTechnologyFocusedIdentifiers] count] > 0;
}

- (NSSet<UIAccessibilityAssistiveTechnologyIdentifier> *)accessibilityAssistiveTechnologyFocusedIdentifiers
{
	NSMutableSet *result = [NSMutableSet set];
	for (NSString *key in focused)
		if ([focused objectForKey:key] == self)
			[result addObject:key];
	return [result count] > 0 ? result : nil;
}

@end

@implementation NSObject (UIAccessibilityAction)

- (BOOL)accessibilityActivate
{
	AXBoolReturnBlock b = [self accessibilityActivateBlock];
	return b != nil ? b() : NO;
}

- (void)accessibilityIncrement
{
	AXVoidReturnBlock b = [self accessibilityIncrementBlock];
	if (b != nil)
		b();
}

- (void)accessibilityDecrement
{
	AXVoidReturnBlock b = [self accessibilityDecrementBlock];
	if (b != nil)
		b();
}

- (BOOL)accessibilityZoomInAtPoint:(CGPoint)point { return NO; }
- (BOOL)accessibilityZoomOutAtPoint:(CGPoint)point { return NO; }
- (BOOL)accessibilityScroll:(UIAccessibilityScrollDirection)direction { return NO; }

- (BOOL)accessibilityPerformEscape
{
	AXBoolReturnBlock b = [self accessibilityPerformEscapeBlock];
	return b != nil ? b() : NO;
}

- (BOOL)accessibilityPerformMagicTap
{
	AXBoolReturnBlock b = [self accessibilityMagicTapBlock];
	return b != nil ? b() : NO;
}

- (NSArray *)accessibilityCustomActions
{
	AXCustomActionsReturnBlock b = [self accessibilityCustomActionsBlock];
	return b != nil ? b() : [self _uiAXStoredValueForKey:@"actions"];
}

- (void)setAccessibilityCustomActions:(NSArray *)actions
{
	[self _uiAXStoreValue:actions forKey:@"actions"];
}

@end

@implementation NSObject (UIAccessibilityDragging)
AX_COPY(NSArray *, accessibilityDragSourceDescriptors, setAccessibilityDragSourceDescriptors, @"drag")
AX_COPY(NSArray *, accessibilityDropPointDescriptors, setAccessibilityDropPointDescriptors, @"drop")
@end

@implementation NSObject (UIAccessibilityHitTest)
- (id)accessibilityHitTest:(CGPoint)point withEvent:(UIEvent *)event { return nil; }
@end

@implementation UIView (UIAccessibilityHitTest)
- (id)accessibilityHitTest:(CGPoint)point withEvent:(UIEvent *)event
{
	return [self hitTest:point withEvent:event];
}
@end

@implementation NSObject (UIAccessibilityTextNavigation)
AX_BLOCK(AXObjectReturnBlock, accessibilityPreviousTextNavigationElementBlock, setAccessibilityPreviousTextNavigationElementBlock)
AX_BLOCK(AXObjectReturnBlock, accessibilityNextTextNavigationElementBlock, setAccessibilityNextTextNavigationElementBlock)

- (id)accessibilityPreviousTextNavigationElement
{
	AXObjectReturnBlock b = [self accessibilityPreviousTextNavigationElementBlock];
	return b != nil ? b() : [self _uiAXStoredValueForKey:@"previousText"];
}

- (void)setAccessibilityPreviousTextNavigationElement:(id)element
{
	[self _uiAXStoreValue:element forKey:@"previousText"];
}

- (id)accessibilityNextTextNavigationElement
{
	AXObjectReturnBlock b = [self accessibilityNextTextNavigationElementBlock];
	return b != nil ? b() : [self _uiAXStoredValueForKey:@"nextText"];
}

- (void)setAccessibilityNextTextNavigationElement:(id)element
{
	[self _uiAXStoreValue:element forKey:@"nextText"];
}
@end

@implementation NSObject (UIAccessibilityTextOperations)
AX_BLOCK(AXUITextInputReturnBlock, accessibilityTextInputResponderBlock, setAccessibilityTextInputResponderBlock)

- (id<UITextInput>)accessibilityTextInputResponder
{
	AXUITextInputReturnBlock b = [self accessibilityTextInputResponderBlock];
	return b != nil ? b() : [self _uiAXStoredValueForKey:@"textInput"];
}

- (void)setAccessibilityTextInputResponder:(id<UITextInput>)responder
{
	[self _uiAXStoreValue:responder forKey:@"textInput"];
}
@end

@implementation NSObject (UIAccessibilityHeaders)
AX_BLOCK(AXArrayReturnBlock, accessibilityHeaderElementsBlock, setAccessibilityHeaderElementsBlock)
@end

#pragma mark - Screen coordinates

/* Windows fill their scene, so window coordinates are UIKit's screen
 * coordinates here (see UIView's convertPoint:toView:). */
CGRect UIAccessibilityConvertFrameToScreenCoordinates(CGRect rect, UIView *view)
{
	return [view convertRect:rect toView:nil];
}

UIBezierPath *UIAccessibilityConvertPathToScreenCoordinates(UIBezierPath *path, UIView *view)
{
	CGPoint origin = [view convertPoint:CGPointZero toView:nil];
	CGPoint x = [view convertPoint:CGPointMake(1, 0) toView:nil];
	CGPoint y = [view convertPoint:CGPointMake(0, 1) toView:nil];
	UIBezierPath *result = [path copy];
	[result applyTransform:CGAffineTransformMake(x.x - origin.x, x.y - origin.y,
	                                             y.x - origin.x, y.y - origin.y, origin.x, origin.y)];
	return result;
}

#pragma mark - Notifications to assistive technologies

/* Screen and layout changes and announcements have native equivalents.
 * Pausing, resuming and page scrolling have none. */
void UIAccessibilityPostNotification(UIAccessibilityNotifications notification, id argument)
{
	if (notification == UIAccessibilityAnnouncementNotification) {
		NSString *text = [argument isKindOfClass:[NSAttributedString class]] ? [argument string] : argument;
		if ([text isKindOfClass:[NSString class]])
			[UIMHAccessibility announce:text];
	} else if (notification == UIAccessibilityScreenChangedNotification
	           || notification == UIAccessibilityLayoutChangedNotification) {
		[UIMHAccessibility postLayoutChanged];
	}
}

#pragma mark - System settings

/* The settings macOS has are read from AppKit through UIKitMacHelper.  The
 * others report what a Mac Catalyst process reports on a macOS 27.3 system with
 * default settings: video autoplay and shake to undo on, the rest off. */
#define AX_STATUS(name, result) BOOL UIAccessibility##name(void) { return result; }
AX_STATUS(IsVoiceOverRunning, [UIMHAccessibility isVoiceOverEnabled])
AX_STATUS(IsSwitchControlRunning, [UIMHAccessibility isSwitchControlEnabled])
AX_STATUS(IsReduceMotionEnabled, [UIMHAccessibility shouldReduceMotion])
AX_STATUS(IsReduceTransparencyEnabled, [UIMHAccessibility shouldReduceTransparency])
AX_STATUS(DarkerSystemColorsEnabled, [UIMHAccessibility shouldIncreaseContrast])
AX_STATUS(IsInvertColorsEnabled, [UIMHAccessibility shouldInvertColors])
AX_STATUS(ShouldDifferentiateWithoutColor, [UIMHAccessibility shouldDifferentiateWithoutColor])
AX_STATUS(IsGrayscaleEnabled, NO)
AX_STATUS(IsBoldTextEnabled, NO)
AX_STATUS(IsMonoAudioEnabled, NO)
AX_STATUS(IsClosedCaptioningEnabled, NO)
AX_STATUS(IsGuidedAccessEnabled, NO)
AX_STATUS(ButtonShapesEnabled, NO)
AX_STATUS(PrefersCrossFadeTransitions, NO)
AX_STATUS(IsVideoAutoplayEnabled, YES)
AX_STATUS(IsSpeakSelectionEnabled, NO)
AX_STATUS(IsSpeakScreenEnabled, NO)
AX_STATUS(IsShakeToUndoEnabled, YES)
AX_STATUS(IsAssistiveTouchRunning, NO)
AX_STATUS(IsOnOffSwitchLabelsEnabled, NO)

UIAccessibilityHearingDeviceEar UIAccessibilityHearingDevicePairedEar(void)
{
	return UIAccessibilityHearingDeviceEarNone;
}

__attribute__((constructor)) static void observeSettings(void)
{
	dispatch_async(dispatch_get_main_queue(), ^{
		struct setting { BOOL (*read)(void); NSNotificationName name; };
		struct setting settings[] = {
			{UIAccessibilityIsVoiceOverRunning, UIAccessibilityVoiceOverStatusDidChangeNotification},
			{UIAccessibilityIsSwitchControlRunning, UIAccessibilitySwitchControlStatusDidChangeNotification},
			{UIAccessibilityIsReduceMotionEnabled, UIAccessibilityReduceMotionStatusDidChangeNotification},
			{UIAccessibilityIsReduceTransparencyEnabled, UIAccessibilityReduceTransparencyStatusDidChangeNotification},
			{UIAccessibilityDarkerSystemColorsEnabled, UIAccessibilityDarkerSystemColorsStatusDidChangeNotification},
			{UIAccessibilityIsInvertColorsEnabled, UIAccessibilityInvertColorsStatusDidChangeNotification},
			{UIAccessibilityShouldDifferentiateWithoutColor, UIAccessibilityShouldDifferentiateWithoutColorDidChangeNotification},
		};
		enum { count = sizeof(settings) / sizeof(settings[0]) };
		NSData *table = [NSData dataWithBytes:settings length:sizeof(settings)];
		NSMutableArray<NSNumber *> *values = [NSMutableArray array];
		for (int i = 0; i < count; i++)
			[values addObject:@(settings[i].read())];
		[UIMHAccessibility observeSettingsWithHandler:^{
			const struct setting *all = [table bytes];
			for (int i = 0; i < count; i++) {
				BOOL now = all[i].read();
				if (now == [values[i] boolValue])
					continue;
				values[i] = @(now);
				[[NSNotificationCenter defaultCenter] postNotificationName:all[i].name object:nil];
			}
		}];
	});
}

#pragma mark - Guided access and zoom

/* Darling has no Guided Access and no zoom lens to drive. */
void UIAccessibilityRequestGuidedAccessSession(BOOL enable, void (^completionHandler)(BOOL))
{
	dispatch_async(dispatch_get_main_queue(), ^{ completionHandler(NO); });
}

UIGuidedAccessRestrictionState UIGuidedAccessRestrictionStateForIdentifier(NSString *identifier)
{
	return UIGuidedAccessRestrictionStateAllow;
}

void UIGuidedAccessConfigureAccessibilityFeatures(UIGuidedAccessAccessibilityFeature features, BOOL enabled,
                                                  void (^completion)(BOOL, NSError *))
{
	dispatch_async(dispatch_get_main_queue(), ^{
		completion(NO, [NSError errorWithDomain:UIGuidedAccessErrorDomain
		                                   code:UIGuidedAccessErrorPermissionDenied userInfo:nil]);
	});
}

void UIAccessibilityZoomFocusChanged(UIAccessibilityZoomType type, CGRect frame, UIView *view) {}
void UIAccessibilityRegisterGestureConflictWithZoom(void) {}

#pragma mark - Content size categories

/* Position in the documented order, smallest first; -1 for unspecified. */
static NSInteger categoryRank(UIContentSizeCategory category)
{
	NSArray *order = @[UIContentSizeCategoryExtraSmall, UIContentSizeCategorySmall, UIContentSizeCategoryMedium,
	                   UIContentSizeCategoryLarge, UIContentSizeCategoryExtraLarge, UIContentSizeCategoryExtraExtraLarge,
	                   UIContentSizeCategoryExtraExtraExtraLarge, UIContentSizeCategoryAccessibilityMedium,
	                   UIContentSizeCategoryAccessibilityLarge, UIContentSizeCategoryAccessibilityExtraLarge,
	                   UIContentSizeCategoryAccessibilityExtraExtraLarge,
	                   UIContentSizeCategoryAccessibilityExtraExtraExtraLarge];
	NSUInteger index = [order indexOfObject:category];
	return index == NSNotFound ? -1 : (NSInteger)index;
}

BOOL UIContentSizeCategoryIsAccessibilityCategory(UIContentSizeCategory category)
{
	return categoryRank(category) >= categoryRank(UIContentSizeCategoryAccessibilityMedium);
}

NSComparisonResult UIContentSizeCategoryCompareToCategory(UIContentSizeCategory lhs, UIContentSizeCategory rhs)
{
	NSInteger a = categoryRank(lhs), b = categoryRank(rhs);
	return a < b ? NSOrderedAscending : a > b ? NSOrderedDescending : NSOrderedSame;
}
