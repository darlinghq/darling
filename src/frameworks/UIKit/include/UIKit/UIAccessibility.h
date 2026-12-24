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
#ifndef UIKIT_UIACCESSIBILITY_H
#define UIKIT_UIACCESSIBILITY_H

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <UIKit/UIKitDefines.h>
#import <UIKit/UIAccessibilityConstants.h>

NS_ASSUME_NONNULL_BEGIN

@class UIView, UIBezierPath, UIEvent, UIAccessibilityCustomAction, UIAccessibilityLocationDescriptor;
@protocol UITextInput;

typedef NS_ENUM(NSInteger, UIAccessibilityScrollDirection) {
	UIAccessibilityScrollDirectionRight = 1,
	UIAccessibilityScrollDirectionLeft,
	UIAccessibilityScrollDirectionUp,
	UIAccessibilityScrollDirectionDown,
	UIAccessibilityScrollDirectionNext,
	UIAccessibilityScrollDirectionPrevious,
};

typedef BOOL (^AXBoolReturnBlock)(void);
typedef NSString *_Nullable (^AXStringReturnBlock)(void);
typedef NSArray<NSString *> *_Nullable (^AXStringArrayReturnBlock)(void);
typedef NSAttributedString *_Nullable (^AXAttributedStringReturnBlock)(void);
typedef NSArray<NSAttributedString *> *_Nullable (^AXAttributedStringArrayReturnBlock)(void);
typedef CGRect (^AXRectReturnBlock)(void);
typedef UIBezierPath *_Nullable (^AXPathReturnBlock)(void);
typedef CGPoint (^AXPointReturnBlock)(void);
typedef id _Nullable (^AXObjectReturnBlock)(void);
typedef NSArray *_Nullable (^AXArrayReturnBlock)(void);
typedef void (^AXVoidReturnBlock)(void);
typedef UIAccessibilityTraits (^AXTraitsReturnBlock)(void);
typedef UIAccessibilityNavigationStyle (^AXNavigationStyleReturnBlock)(void);
typedef UIAccessibilityContainerType (^AXContainerTypeReturnBlock)(void);
typedef UIAccessibilityTextualContext _Nullable (^AXTextualContextReturnBlock)(void);
typedef NSArray<UIAccessibilityCustomAction *> *_Nullable (^AXCustomActionsReturnBlock)(void);
typedef id<UITextInput> _Nullable (^AXUITextInputReturnBlock)(void);

/* The informal protocol every object answers.  A block property, where set,
 * takes precedence over the plain value of the same name. */
@interface NSObject (UIAccessibility)
@property (nonatomic) BOOL isAccessibilityElement;
@property (nullable, nonatomic, copy) NSString *accessibilityLabel;
@property (nullable, nonatomic, copy) NSAttributedString *accessibilityAttributedLabel;
@property (nullable, nonatomic, copy) NSString *accessibilityHint;
@property (nullable, nonatomic, copy) NSAttributedString *accessibilityAttributedHint;
@property (nullable, nonatomic, copy) NSString *accessibilityValue;
@property (nullable, nonatomic, copy) NSAttributedString *accessibilityAttributedValue;
@property (nonatomic) UIAccessibilityTraits accessibilityTraits;
@property (nonatomic) CGRect accessibilityFrame;
@property (nullable, nonatomic, copy) UIBezierPath *accessibilityPath;
@property (nonatomic) CGPoint accessibilityActivationPoint;
@property (nullable, nonatomic, strong) NSString *accessibilityLanguage;
@property (nonatomic) BOOL accessibilityElementsHidden;
@property (nonatomic) BOOL accessibilityViewIsModal;
@property (nonatomic) BOOL shouldGroupAccessibilityChildren;
@property (nonatomic) UIAccessibilityNavigationStyle accessibilityNavigationStyle;
@property (nonatomic) BOOL accessibilityRespondsToUserInteraction;
@property (null_resettable, nonatomic, strong) NSArray<NSString *> *accessibilityUserInputLabels;
@property (null_resettable, nonatomic, copy) NSArray<NSAttributedString *> *accessibilityAttributedUserInputLabels;
@property (nullable, nonatomic, strong) UIAccessibilityTextualContext accessibilityTextualContext;
@property (nonatomic, assign) UIAccessibilityDirectTouchOptions accessibilityDirectTouchOptions;
@property (nonatomic, assign) UIAccessibilityExpandedStatus accessibilityExpandedStatus;

@property (nullable, nonatomic, copy) AXBoolReturnBlock isAccessibilityElementBlock;
@property (nullable, nonatomic, copy) AXStringReturnBlock accessibilityLabelBlock;
@property (nullable, nonatomic, copy) AXStringReturnBlock accessibilityValueBlock;
@property (nullable, nonatomic, copy) AXStringReturnBlock accessibilityHintBlock;
@property (nullable, nonatomic, copy) AXTraitsReturnBlock accessibilityTraitsBlock;
@property (nullable, nonatomic, copy) AXStringReturnBlock accessibilityIdentifierBlock;
@property (nullable, nonatomic, copy) AXAttributedStringReturnBlock accessibilityAttributedLabelBlock;
@property (nullable, nonatomic, copy) AXAttributedStringReturnBlock accessibilityAttributedHintBlock;
@property (nullable, nonatomic, copy) AXStringReturnBlock accessibilityLanguageBlock;
@property (nullable, nonatomic, copy) AXTextualContextReturnBlock accessibilityTextualContextBlock;
@property (nullable, nonatomic, copy) AXStringArrayReturnBlock accessibilityUserInputLabelsBlock;
@property (nullable, nonatomic, copy) AXAttributedStringArrayReturnBlock accessibilityAttributedUserInputLabelsBlock;
@property (nullable, nonatomic, copy) AXAttributedStringReturnBlock accessibilityAttributedValueBlock;
@property (nullable, nonatomic, copy) AXBoolReturnBlock accessibilityElementsHiddenBlock;
@property (nullable, nonatomic, copy) AXBoolReturnBlock accessibilityRespondsToUserInteractionBlock;
@property (nullable, nonatomic, copy) AXBoolReturnBlock accessibilityViewIsModalBlock;
@property (nullable, nonatomic, copy) AXBoolReturnBlock accessibilityShouldGroupAccessibilityChildrenBlock;
@property (nullable, nonatomic, copy) AXArrayReturnBlock accessibilityElementsBlock;
@property (nullable, nonatomic, copy) AXContainerTypeReturnBlock accessibilityContainerTypeBlock;
@property (nullable, nonatomic, copy) AXPointReturnBlock accessibilityActivationPointBlock;
@property (nullable, nonatomic, copy) AXRectReturnBlock accessibilityFrameBlock;
@property (nullable, nonatomic, copy) AXNavigationStyleReturnBlock accessibilityNavigationStyleBlock;
@property (nullable, nonatomic, copy) AXPathReturnBlock accessibilityPathBlock;
@property (nullable, nonatomic, copy) UIAccessibilityExpandedStatus (^accessibilityExpandedStatusBlock)(void);
@property (nullable, nonatomic, copy) AXArrayReturnBlock automationElementsBlock;
@property (nullable, nonatomic, copy) AXBoolReturnBlock accessibilityActivateBlock;
@property (nullable, nonatomic, copy) AXVoidReturnBlock accessibilityIncrementBlock;
@property (nullable, nonatomic, copy) AXVoidReturnBlock accessibilityDecrementBlock;
@property (nullable, nonatomic, copy) AXBoolReturnBlock accessibilityPerformEscapeBlock;
@property (nullable, nonatomic, copy) AXBoolReturnBlock accessibilityMagicTapBlock;
@property (nullable, nonatomic, copy) AXCustomActionsReturnBlock accessibilityCustomActionsBlock;
@end

@interface NSObject (UIAccessibilityFocus)
- (void)accessibilityElementDidBecomeFocused;
- (void)accessibilityElementDidLoseFocus;
- (BOOL)accessibilityElementIsFocused;
- (nullable NSSet<UIAccessibilityAssistiveTechnologyIdentifier> *)accessibilityAssistiveTechnologyFocusedIdentifiers;
@end

@interface NSObject (UIAccessibilityAction)
- (BOOL)accessibilityActivate;
- (void)accessibilityIncrement;
- (void)accessibilityDecrement;
- (BOOL)accessibilityZoomInAtPoint:(CGPoint)point;
- (BOOL)accessibilityZoomOutAtPoint:(CGPoint)point;
- (BOOL)accessibilityScroll:(UIAccessibilityScrollDirection)direction;
- (BOOL)accessibilityPerformEscape;
- (BOOL)accessibilityPerformMagicTap;
@property (nullable, nonatomic, strong) NSArray<UIAccessibilityCustomAction *> *accessibilityCustomActions;
@end

@protocol UIAccessibilityReadingContent
- (NSInteger)accessibilityLineNumberForPoint:(CGPoint)point;
- (nullable NSString *)accessibilityContentForLineNumber:(NSInteger)lineNumber;
- (CGRect)accessibilityFrameForLineNumber:(NSInteger)lineNumber;
- (nullable NSString *)accessibilityPageContent;
@optional
- (nullable NSAttributedString *)accessibilityAttributedContentForLineNumber:(NSInteger)lineNumber;
- (nullable NSAttributedString *)accessibilityAttributedPageContent;
@end

@interface NSObject (UIAccessibilityDragging)
@property (nullable, nonatomic, copy) NSArray<UIAccessibilityLocationDescriptor *> *accessibilityDragSourceDescriptors;
@property (nullable, nonatomic, copy) NSArray<UIAccessibilityLocationDescriptor *> *accessibilityDropPointDescriptors;
@end

@interface NSObject (UIAccessibilityHitTest)
- (nullable id)accessibilityHitTest:(CGPoint)point withEvent:(nullable UIEvent *)event;
@end

@interface NSObject (UIAccessibilityTextNavigation)
@property (nullable, nonatomic, strong) id accessibilityPreviousTextNavigationElement;
@property (nullable, nonatomic, strong) id accessibilityNextTextNavigationElement;
@property (nullable, nonatomic, copy) AXObjectReturnBlock accessibilityPreviousTextNavigationElementBlock;
@property (nullable, nonatomic, copy) AXObjectReturnBlock accessibilityNextTextNavigationElementBlock;
@end

@interface NSObject (UIAccessibilityTextOperations)
@property (nullable, nonatomic, weak) id<UITextInput> accessibilityTextInputResponder;
@property (nullable, nonatomic, copy) AXUITextInputReturnBlock accessibilityTextInputResponderBlock;
@end

@interface NSObject (UIAccessibilityHeaders)
@property (nullable, nonatomic, copy) AXArrayReturnBlock accessibilityHeaderElementsBlock;
@end

UIKIT_EXTERN id _Nullable UIAccessibilityFocusedElement(UIAccessibilityAssistiveTechnologyIdentifier _Nullable assistiveTechnologyIdentifier);
UIKIT_EXTERN CGRect UIAccessibilityConvertFrameToScreenCoordinates(CGRect rect, UIView *view);
UIKIT_EXTERN UIBezierPath *UIAccessibilityConvertPathToScreenCoordinates(UIBezierPath *path, UIView *view);
UIKIT_EXTERN void UIAccessibilityPostNotification(UIAccessibilityNotifications notification, id _Nullable argument);

UIKIT_EXTERN BOOL UIAccessibilityIsVoiceOverRunning(void);
UIKIT_EXTERN NSNotificationName const UIAccessibilityVoiceOverStatusDidChangeNotification;
UIKIT_EXTERN BOOL UIAccessibilityIsMonoAudioEnabled(void);
UIKIT_EXTERN NSNotificationName const UIAccessibilityMonoAudioStatusDidChangeNotification;
UIKIT_EXTERN BOOL UIAccessibilityIsClosedCaptioningEnabled(void);
UIKIT_EXTERN NSNotificationName const UIAccessibilityClosedCaptioningStatusDidChangeNotification;
UIKIT_EXTERN BOOL UIAccessibilityIsInvertColorsEnabled(void);
UIKIT_EXTERN NSNotificationName const UIAccessibilityInvertColorsStatusDidChangeNotification;
UIKIT_EXTERN BOOL UIAccessibilityIsGuidedAccessEnabled(void);
UIKIT_EXTERN NSNotificationName const UIAccessibilityGuidedAccessStatusDidChangeNotification;
UIKIT_EXTERN BOOL UIAccessibilityIsBoldTextEnabled(void);
UIKIT_EXTERN NSNotificationName const UIAccessibilityBoldTextStatusDidChangeNotification;
UIKIT_EXTERN BOOL UIAccessibilityButtonShapesEnabled(void);
UIKIT_EXTERN NSNotificationName const UIAccessibilityButtonShapesEnabledStatusDidChangeNotification;
UIKIT_EXTERN BOOL UIAccessibilityIsGrayscaleEnabled(void);
UIKIT_EXTERN NSNotificationName const UIAccessibilityGrayscaleStatusDidChangeNotification;
UIKIT_EXTERN BOOL UIAccessibilityIsReduceTransparencyEnabled(void);
UIKIT_EXTERN NSNotificationName const UIAccessibilityReduceTransparencyStatusDidChangeNotification;
UIKIT_EXTERN BOOL UIAccessibilityIsReduceMotionEnabled(void);
UIKIT_EXTERN NSNotificationName const UIAccessibilityReduceMotionStatusDidChangeNotification;
UIKIT_EXTERN BOOL UIAccessibilityPrefersCrossFadeTransitions(void);
UIKIT_EXTERN NSNotificationName const UIAccessibilityPrefersCrossFadeTransitionsStatusDidChangeNotification;
UIKIT_EXTERN BOOL UIAccessibilityIsVideoAutoplayEnabled(void);
UIKIT_EXTERN NSNotificationName const UIAccessibilityVideoAutoplayStatusDidChangeNotification;
UIKIT_EXTERN BOOL UIAccessibilityDarkerSystemColorsEnabled(void);
UIKIT_EXTERN NSNotificationName const UIAccessibilityDarkerSystemColorsStatusDidChangeNotification;
UIKIT_EXTERN BOOL UIAccessibilityIsSwitchControlRunning(void);
UIKIT_EXTERN NSNotificationName const UIAccessibilitySwitchControlStatusDidChangeNotification;
UIKIT_EXTERN BOOL UIAccessibilityIsSpeakSelectionEnabled(void);
UIKIT_EXTERN NSNotificationName const UIAccessibilitySpeakSelectionStatusDidChangeNotification;
UIKIT_EXTERN BOOL UIAccessibilityIsSpeakScreenEnabled(void);
UIKIT_EXTERN NSNotificationName const UIAccessibilitySpeakScreenStatusDidChangeNotification;
UIKIT_EXTERN BOOL UIAccessibilityIsShakeToUndoEnabled(void);
UIKIT_EXTERN NSNotificationName const UIAccessibilityShakeToUndoDidChangeNotification;
UIKIT_EXTERN BOOL UIAccessibilityIsAssistiveTouchRunning(void);
UIKIT_EXTERN NSNotificationName const UIAccessibilityAssistiveTouchStatusDidChangeNotification;
UIKIT_EXTERN BOOL UIAccessibilityShouldDifferentiateWithoutColor(void);
UIKIT_EXTERN NSNotificationName const UIAccessibilityShouldDifferentiateWithoutColorDidChangeNotification;
UIKIT_EXTERN BOOL UIAccessibilityIsOnOffSwitchLabelsEnabled(void);
UIKIT_EXTERN NSNotificationName const UIAccessibilityOnOffSwitchLabelsDidChangeNotification;
UIKIT_EXTERN NSString *const UIAccessibilityVoiceOverStatusChanged;
typedef NS_OPTIONS(NSUInteger, UIAccessibilityHearingDeviceEar) {
	UIAccessibilityHearingDeviceEarNone = 0,
	UIAccessibilityHearingDeviceEarLeft = 1 << 1,
	UIAccessibilityHearingDeviceEarRight = 1 << 2,
	UIAccessibilityHearingDeviceEarBoth = UIAccessibilityHearingDeviceEarLeft | UIAccessibilityHearingDeviceEarRight,
};
UIKIT_EXTERN UIAccessibilityHearingDeviceEar UIAccessibilityHearingDevicePairedEar(void);
UIKIT_EXTERN NSNotificationName const UIAccessibilityHearingDevicePairedEarDidChangeNotification;
UIKIT_EXTERN void UIAccessibilityRequestGuidedAccessSession(BOOL enable, void (^completionHandler)(BOOL didSucceed));

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UIACCESSIBILITY_H */
