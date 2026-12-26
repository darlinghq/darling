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
#ifndef UIKIT_UIPAGECONTROL_H
#define UIKIT_UIPAGECONTROL_H

#import <UIKit/UIControl.h>
#import <UIKit/UIColor.h>

NS_ASSUME_NONNULL_BEGIN

@interface UIPageControl : UIControl
@property (nonatomic) NSInteger numberOfPages;
@property (nonatomic) NSInteger currentPage;
@property (nonatomic) BOOL hidesForSinglePage;
@property (nullable, nonatomic, strong) UIColor *pageIndicatorTintColor;
@property (nullable, nonatomic, strong) UIColor *currentPageIndicatorTintColor;
@property (nonatomic) BOOL defersCurrentPageDisplay;
- (void)updateCurrentPageDisplay;
- (CGSize)sizeForNumberOfPages:(NSInteger)pageCount;
@end

typedef NS_ENUM(NSInteger, UIPageControlBackgroundStyle) {
	UIPageControlBackgroundStyleAutomatic = 0,
	UIPageControlBackgroundStyleProminent = 1,
	UIPageControlBackgroundStyleMinimal = 2,
};

typedef NS_ENUM(NSInteger, UIPageControlDirection) {
	UIPageControlDirectionNatural = 0,
	UIPageControlDirectionLeftToRight = 1,
	UIPageControlDirectionRightToLeft = 2,
	UIPageControlDirectionTopToBottom = 3,
	UIPageControlDirectionBottomToTop = 4,
};

typedef NS_ENUM(NSInteger, UIPageControlInteractionState) {
	UIPageControlInteractionStateNone = 0,
	UIPageControlInteractionStateDiscrete = 1,
	UIPageControlInteractionStateContinuous = 2,
};

NS_ASSUME_NONNULL_END

#endif

#import <Foundation/NSDate.h>

@class UIImage, UIPageControlProgress, UIPageControlTimerProgress;

NS_ASSUME_NONNULL_BEGIN

@protocol UIPageControlProgressDelegate <NSObject>
@optional
- (float)pageControlProgress:(UIPageControlProgress *)progress initialProgressForPage:(NSInteger)page;
- (void)pageControlProgressVisibilityDidChange:(UIPageControlProgress *)progress;
@end

@protocol UIPageControlTimerProgressDelegate <UIPageControlProgressDelegate>
@optional
- (void)pageControlTimerProgressDidChange:(UIPageControlTimerProgress *)progress;
- (BOOL)pageControlTimerProgress:(UIPageControlTimerProgress *)progress shouldAdvanceToPage:(NSInteger)page;
@end

@interface UIPageControlProgress : NSObject
@property (nullable, nonatomic, weak) id<UIPageControlProgressDelegate> delegate;
@property (nonatomic) float currentProgress;
@property (nonatomic, readonly, getter=isProgressVisible) BOOL progressVisible;
@end

@interface UIPageControlTimerProgress : UIPageControlProgress
- (instancetype)initWithPreferredDuration:(NSTimeInterval)preferredDuration;
- (void)resumeTimer;
- (void)pauseTimer;
- (void)setDuration:(NSTimeInterval)duration forPage:(NSInteger)page;
- (NSTimeInterval)durationForPage:(NSInteger)page;
@property (nullable, nonatomic, weak) id<UIPageControlTimerProgressDelegate> delegate;
@property (nonatomic) BOOL resetsToInitialPageAfterEnd;
@property (nonatomic, readonly, getter=isRunning) BOOL running;
@property (nonatomic) NSTimeInterval preferredDuration;
@end

@interface UIPageControl (UIKitAppearanceAndProgress)
@property (nullable, nonatomic, strong) UIPageControlProgress *progress;
@property (nonatomic) UIPageControlBackgroundStyle backgroundStyle;
@property (nonatomic) UIPageControlDirection direction;
@property (nonatomic, readonly) UIPageControlInteractionState interactionState;
@property (nonatomic) BOOL allowsContinuousInteraction;
@property (nullable, nonatomic, strong) UIImage *preferredIndicatorImage;
@property (nullable, nonatomic, strong) UIImage *preferredCurrentPageIndicatorImage;
- (nullable UIImage *)indicatorImageForPage:(NSInteger)page;
- (void)setIndicatorImage:(nullable UIImage *)image forPage:(NSInteger)page;
- (nullable UIImage *)currentPageIndicatorImageForPage:(NSInteger)page;
- (void)setCurrentPageIndicatorImage:(nullable UIImage *)image forPage:(NSInteger)page;
@end

NS_ASSUME_NONNULL_END
