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

#ifndef UIKIT_UIPANGESTURERECOGNIZER_H
#define UIKIT_UIPANGESTURERECOGNIZER_H

#import <UIKit/UIGestureRecognizer.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_OPTIONS(NSInteger, UIScrollTypeMask) {
	UIScrollTypeMaskDiscrete = 1 << 0,
	UIScrollTypeMaskContinuous = 1 << 1,
	UIScrollTypeMaskAll = UIScrollTypeMaskDiscrete | UIScrollTypeMaskContinuous,
};

@interface UIPanGestureRecognizer : UIGestureRecognizer
@property (nonatomic) NSUInteger minimumNumberOfTouches;
@property (nonatomic) NSUInteger maximumNumberOfTouches;
@property (nonatomic) UIScrollTypeMask allowedScrollTypesMask;
- (CGPoint)translationInView:(nullable UIView *)view;
- (void)setTranslation:(CGPoint)translation inView:(nullable UIView *)view;
- (CGPoint)velocityInView:(nullable UIView *)view;
@end

typedef NS_ENUM(NSUInteger, UIScrollType) {
	UIScrollTypeDiscrete = 0,
	UIScrollTypeContinuous = 1,
};

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UIPANGESTURERECOGNIZER_H */
