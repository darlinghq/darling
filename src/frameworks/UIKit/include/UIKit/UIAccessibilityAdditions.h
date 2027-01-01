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
#ifndef UIKIT_UIACCESSIBILITYADDITIONS_H
#define UIKIT_UIACCESSIBILITYADDITIONS_H

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <UIKit/UIView.h>
#import <UIKit/UIImageView.h>
#import <UIKit/UIButton.h>
#import <UIKit/UIColor.h>
#import <UIKit/UIPickerView.h>
#import <UIKit/UIScrollView.h>

NS_ASSUME_NONNULL_BEGIN

@protocol UIPickerViewAccessibilityDelegate <UIPickerViewDelegate>
@optional
- (nullable NSString *)pickerView:(UIPickerView *)pickerView accessibilityLabelForComponent:(NSInteger)component;
- (nullable NSString *)pickerView:(UIPickerView *)pickerView accessibilityHintForComponent:(NSInteger)component;
- (NSArray<NSString *> *)pickerView:(UIPickerView *)pickerView accessibilityUserInputLabelsForComponent:(NSInteger)component;
- (nullable NSAttributedString *)pickerView:(UIPickerView *)pickerView accessibilityAttributedLabelForComponent:(NSInteger)component;
- (nullable NSAttributedString *)pickerView:(UIPickerView *)pickerView accessibilityAttributedHintForComponent:(NSInteger)component;
- (NSArray<NSAttributedString *> *)pickerView:(UIPickerView *)pickerView accessibilityAttributedUserInputLabelsForComponent:(NSInteger)component;
@end

@protocol UIScrollViewAccessibilityDelegate <UIScrollViewDelegate>
@optional
- (nullable NSString *)accessibilityScrollStatusForScrollView:(UIScrollView *)scrollView;
- (nullable NSAttributedString *)accessibilityAttributedScrollStatusForScrollView:(UIScrollView *)scrollView;
@end

@interface UIView (UIAccessibilityInvertColors)
@property (nonatomic) BOOL accessibilityIgnoresInvertColors;
@end

@interface UIColor (UIAccessibility)
@property (nonatomic, readonly) NSString *accessibilityName;
@end

@protocol UIAccessibilityContentSizeCategoryImageAdjusting <NSObject>
@property (nonatomic) BOOL adjustsImageSizeForAccessibilityContentSizeCategory;
@end

@interface UIImageView (UIAccessibilityContentSizeCategoryImageAdjusting) <UIAccessibilityContentSizeCategoryImageAdjusting>
@end
@interface UIButton (UIAccessibilityContentSizeCategoryImageAdjusting) <UIAccessibilityContentSizeCategoryImageAdjusting>
@end

typedef NS_ENUM(NSInteger, UIAccessibilityZoomType) {
	UIAccessibilityZoomTypeInsertionPoint,
};
UIKIT_EXTERN void UIAccessibilityZoomFocusChanged(UIAccessibilityZoomType type, CGRect frame, UIView *view);
UIKIT_EXTERN void UIAccessibilityRegisterGestureConflictWithZoom(void);

UIKIT_EXTERN NSErrorDomain const UIGuidedAccessErrorDomain;
typedef NS_ERROR_ENUM(UIGuidedAccessErrorDomain, UIGuidedAccessErrorCode) {
	UIGuidedAccessErrorPermissionDenied,
	UIGuidedAccessErrorFailed = NSIntegerMax,
};
typedef NS_ENUM(NSInteger, UIGuidedAccessRestrictionState) {
	UIGuidedAccessRestrictionStateAllow,
	UIGuidedAccessRestrictionStateDeny,
};
typedef NS_OPTIONS(NSUInteger, UIGuidedAccessAccessibilityFeature) {
	UIGuidedAccessAccessibilityFeatureVoiceOver = 1 << 0,
	UIGuidedAccessAccessibilityFeatureZoom = 1 << 1,
	UIGuidedAccessAccessibilityFeatureAssistiveTouch = 1 << 2,
	UIGuidedAccessAccessibilityFeatureInvertColors = 1 << 3,
	UIGuidedAccessAccessibilityFeatureGrayscaleDisplay = 1 << 4,
};

@protocol UIGuidedAccessRestrictionDelegate <NSObject>
@property (nonatomic, readonly, nullable) NSArray<NSString *> *guidedAccessRestrictionIdentifiers;
- (void)guidedAccessRestrictionWithIdentifier:(NSString *)restrictionIdentifier didChangeState:(UIGuidedAccessRestrictionState)newRestrictionState;
- (nullable NSString *)textForGuidedAccessRestrictionWithIdentifier:(NSString *)restrictionIdentifier;
@optional
- (nullable NSString *)detailTextForGuidedAccessRestrictionWithIdentifier:(NSString *)restrictionIdentifier;
@end

UIKIT_EXTERN UIGuidedAccessRestrictionState UIGuidedAccessRestrictionStateForIdentifier(NSString *restrictionIdentifier);
UIKIT_EXTERN void UIGuidedAccessConfigureAccessibilityFeatures(UIGuidedAccessAccessibilityFeature features, BOOL enabled, void (^completion)(BOOL success, NSError *_Nullable error));

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UIACCESSIBILITYADDITIONS_H */
