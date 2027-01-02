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
#import <UIKit/UIFeedbackGenerator.h>

@implementation UIFeedbackGenerator
+ (instancetype)feedbackGeneratorForView:(UIView *)view { return [[self alloc] init]; }
- (void)prepare { }
@end

@implementation UIImpactFeedbackGenerator
+ (instancetype)feedbackGeneratorWithStyle:(UIImpactFeedbackStyle)style forView:(UIView *)view
{
	return [[self alloc] initWithStyle:style];
}
- (instancetype)initWithStyle:(UIImpactFeedbackStyle)style { return [super init]; }
- (void)impactOccurred { }
- (void)impactOccurredAtLocation:(CGPoint)location { }
- (void)impactOccurredWithIntensity:(CGFloat)intensity { }
- (void)impactOccurredWithIntensity:(CGFloat)intensity atLocation:(CGPoint)location { }
@end

@implementation UINotificationFeedbackGenerator
- (void)notificationOccurred:(UINotificationFeedbackType)type { }
- (void)notificationOccurred:(UINotificationFeedbackType)type atLocation:(CGPoint)location { }
@end

@implementation UISelectionFeedbackGenerator
- (void)selectionChanged { }
- (void)selectionChangedAtLocation:(CGPoint)location { }
@end

@implementation UICanvasFeedbackGenerator
- (void)alignmentOccurredAtLocation:(CGPoint)location { }
- (void)pathCompletedAtLocation:(CGPoint)location { }
@end
