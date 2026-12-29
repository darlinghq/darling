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
#ifndef UIKIT_UIDATEPICKER_H
#define UIKIT_UIDATEPICKER_H

#import <UIKit/UIControl.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, UIDatePickerMode) {
	UIDatePickerModeTime,
	UIDatePickerModeDate,
	UIDatePickerModeDateAndTime,
	UIDatePickerModeCountDownTimer,
	UIDatePickerModeYearAndMonth = 4,
};

typedef NS_ENUM(NSInteger, UIDatePickerStyle) {
	UIDatePickerStyleAutomatic,
	UIDatePickerStyleWheels,
	UIDatePickerStyleCompact,
	UIDatePickerStyleInline,
};

@interface UIDatePicker : UIControl
@property (nonatomic) UIDatePickerMode datePickerMode;
@property (null_resettable, nonatomic, strong) NSDate *date;
- (void)setDate:(NSDate *)date animated:(BOOL)animated;
@property (nullable, nonatomic, strong) NSDate *minimumDate;
@property (nullable, nonatomic, strong) NSDate *maximumDate;
@property (null_resettable, nonatomic, strong) NSLocale *locale;
@property (null_resettable, nonatomic, copy) NSCalendar *calendar;
@property (nullable, nonatomic, strong) NSTimeZone *timeZone;
@property (nonatomic) NSTimeInterval countDownDuration;
@property (nonatomic) NSInteger minuteInterval;
@property (nonatomic) UIDatePickerStyle preferredDatePickerStyle;
@property (nonatomic, readonly) UIDatePickerStyle datePickerStyle;
@end

NS_ASSUME_NONNULL_END

#endif
