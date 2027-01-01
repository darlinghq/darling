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
#ifndef UIKIT_UIFEEDBACKGENERATOR_H
#define UIKIT_UIFEEDBACKGENERATOR_H

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>

NS_ASSUME_NONNULL_BEGIN

@class UIView;

/* Haptics: a Mac has no haptic engine for these, so the calls succeed and do
 * nothing. */
@interface UIFeedbackGenerator : NSObject
+ (instancetype)feedbackGeneratorForView:(UIView *)view;
- (void)prepare;
@end

typedef NS_ENUM(NSInteger, UIImpactFeedbackStyle) {
	UIImpactFeedbackStyleLight,
	UIImpactFeedbackStyleMedium,
	UIImpactFeedbackStyleHeavy,
	UIImpactFeedbackStyleSoft,
	UIImpactFeedbackStyleRigid,
};

@interface UIImpactFeedbackGenerator : UIFeedbackGenerator
+ (instancetype)feedbackGeneratorWithStyle:(UIImpactFeedbackStyle)style forView:(UIView *)view;
- (instancetype)initWithStyle:(UIImpactFeedbackStyle)style;
- (void)impactOccurred;
- (void)impactOccurredAtLocation:(CGPoint)location;
- (void)impactOccurredWithIntensity:(CGFloat)intensity NS_SWIFT_NAME(impactOccurred(intensity:));
- (void)impactOccurredWithIntensity:(CGFloat)intensity atLocation:(CGPoint)location NS_SWIFT_NAME(impactOccurred(intensity:at:));
@end

typedef NS_ENUM(NSInteger, UINotificationFeedbackType) {
	UINotificationFeedbackTypeSuccess,
	UINotificationFeedbackTypeWarning,
	UINotificationFeedbackTypeError,
};

@interface UINotificationFeedbackGenerator : UIFeedbackGenerator
- (void)notificationOccurred:(UINotificationFeedbackType)notificationType;
- (void)notificationOccurred:(UINotificationFeedbackType)notificationType atLocation:(CGPoint)location;
@end

@interface UISelectionFeedbackGenerator : UIFeedbackGenerator
- (void)selectionChanged;
- (void)selectionChangedAtLocation:(CGPoint)location;
@end

@interface UICanvasFeedbackGenerator : UIFeedbackGenerator
- (void)alignmentOccurredAtLocation:(CGPoint)location;
- (void)pathCompletedAtLocation:(CGPoint)location;
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UIFEEDBACKGENERATOR_H */
