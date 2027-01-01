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

#pragma once

#import <UIKit/UIView.h>
#import <UIKit/UICalendarViewDecoration.h>
#import <UIKit/UIFontDescriptor.h>

NS_ASSUME_NONNULL_BEGIN

@class UICalendarView, UICalendarViewDecoration, UICalendarSelection, UICalendarSelectionSingleDate,
    UICalendarSelectionMultiDate, UICalendarSelectionWeekOfYear, UIImage, UIColor;

@protocol UICalendarViewDelegate <NSObject>
@optional
- (nullable UICalendarViewDecoration *)calendarView:(UICalendarView *)calendarView decorationForDateComponents:(NSDateComponents *)dateComponents;
- (void)calendarView:(UICalendarView *)calendarView didChangeVisibleDateComponentsFrom:(NSDateComponents *)previousDateComponents;
@end

@protocol UICalendarSelectionSingleDateDelegate <NSObject>
- (void)dateSelection:(UICalendarSelectionSingleDate *)selection didSelectDate:(nullable NSDateComponents *)dateComponents;
@optional
- (BOOL)dateSelection:(UICalendarSelectionSingleDate *)selection canSelectDate:(nullable NSDateComponents *)dateComponents;
@end

@protocol UICalendarSelectionMultiDateDelegate <NSObject>
- (void)multiDateSelection:(UICalendarSelectionMultiDate *)selection didSelectDate:(NSDateComponents *)dateComponents;
- (void)multiDateSelection:(UICalendarSelectionMultiDate *)selection didDeselectDate:(NSDateComponents *)dateComponents;
@optional
- (BOOL)multiDateSelection:(UICalendarSelectionMultiDate *)selection canSelectDate:(NSDateComponents *)dateComponents;
- (BOOL)multiDateSelection:(UICalendarSelectionMultiDate *)selection canDeselectDate:(NSDateComponents *)dateComponents;
@end

@protocol UICalendarSelectionWeekOfYearDelegate <NSObject>
- (void)weekOfYearSelection:(UICalendarSelectionWeekOfYear *)selection didSelectWeekOfYear:(nullable NSDateComponents *)weekOfYearComponents;
@optional
- (BOOL)weekOfYearSelection:(UICalendarSelectionWeekOfYear *)selection canSelectWeekOfYear:(nullable NSDateComponents *)weekOfYearComponents;
@end

@interface UICalendarSelection : NSObject
- (void)updateSelectableDates;
@end

@interface UICalendarSelectionSingleDate : UICalendarSelection
- (instancetype)initWithDelegate:(nullable id<UICalendarSelectionSingleDateDelegate>)delegate;
@property (nullable, nonatomic, readonly, weak) id<UICalendarSelectionSingleDateDelegate> delegate;
@property (nullable, nonatomic, copy) NSDateComponents *selectedDate;
- (void)setSelectedDate:(nullable NSDateComponents *)selectedDate animated:(BOOL)animated;
@end

@interface UICalendarSelectionMultiDate : UICalendarSelection
- (instancetype)initWithDelegate:(nullable id<UICalendarSelectionMultiDateDelegate>)delegate;
@property (nullable, nonatomic, readonly, weak) id<UICalendarSelectionMultiDateDelegate> delegate;
@property (nonatomic, copy) NSArray<NSDateComponents *> *selectedDates;
- (void)setSelectedDates:(NSArray<NSDateComponents *> *)selectedDates animated:(BOOL)animated;
@end

@interface UICalendarSelectionWeekOfYear : UICalendarSelection
- (instancetype)initWithDelegate:(nullable id<UICalendarSelectionWeekOfYearDelegate>)delegate;
@property (nullable, nonatomic, readonly, weak) id<UICalendarSelectionWeekOfYearDelegate> delegate;
@property (nullable, nonatomic, copy) NSDateComponents *selectedWeekOfYear;
- (void)setSelectedWeekOfYear:(nullable NSDateComponents *)selectedWeekOfYear animated:(BOOL)animated;
@end

@interface UICalendarViewDecoration : NSObject
- (instancetype)init;
- (instancetype)initWithImage:(nullable UIImage *)image color:(nullable UIColor *)color size:(UICalendarViewDecorationSize)size;
- (instancetype)initWithCustomViewProvider:(UIView * (^)(void))customViewProvider;
+ (instancetype)decorationWithColor:(nullable UIColor *)color size:(UICalendarViewDecorationSize)size;
+ (instancetype)decorationWithImage:(nullable UIImage *)image;
+ (instancetype)decorationWithImage:(nullable UIImage *)image color:(nullable UIColor *)color size:(UICalendarViewDecorationSize)size;
+ (instancetype)decorationWithCustomViewProvider:(UIView * (^)(void))customViewProvider;
@end

@interface UICalendarView : UIView
@property (nullable, nonatomic, weak) id<UICalendarViewDelegate> delegate;
@property (nullable, nonatomic, strong) UICalendarSelection *selectionBehavior;
@property (null_resettable, nonatomic, strong) NSLocale *locale;
@property (null_resettable, nonatomic, copy) NSCalendar *calendar;
@property (nullable, nonatomic, strong) NSTimeZone *timeZone;
@property (nonatomic, copy) UIFontDescriptorSystemDesign fontDesign;
@property (nonatomic, copy) NSDateInterval *availableDateRange;
@property (nonatomic, copy) NSDateComponents *visibleDateComponents;
@property (nonatomic) BOOL wantsDateDecorations;
- (void)setVisibleDateComponents:(NSDateComponents *)dateComponents animated:(BOOL)animated;
- (void)reloadDecorationsForDateComponents:(NSArray<NSDateComponents *> *)dates animated:(BOOL)animated;
@end

NS_ASSUME_NONNULL_END
