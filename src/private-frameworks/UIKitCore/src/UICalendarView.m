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


#import <UIKit/UIKit.h>

/* The data model of UICalendarView and its selection behaviours.  The month
 * grid is not drawn yet, so no selection or decoration is requested from the
 * delegates. */

@implementation UICalendarSelection
- (void)updateSelectableDates {}
@end

@implementation UICalendarSelectionSingleDate {
	__weak id<UICalendarSelectionSingleDateDelegate> _delegate;
}

- (instancetype)initWithDelegate:(id<UICalendarSelectionSingleDateDelegate>)delegate
{
	if ((self = [super init]))
		_delegate = delegate;
	return self;
}

- (id<UICalendarSelectionSingleDateDelegate>)delegate { return _delegate; }
- (void)setSelectedDate:(NSDateComponents *)selectedDate animated:(BOOL)animated { self.selectedDate = selectedDate; }

@end

@implementation UICalendarSelectionMultiDate {
	__weak id<UICalendarSelectionMultiDateDelegate> _delegate;
	NSArray<NSDateComponents *> *_selectedDates;
}

- (instancetype)initWithDelegate:(id<UICalendarSelectionMultiDateDelegate>)delegate
{
	if ((self = [super init])) {
		_delegate = delegate;
		_selectedDates = @[];
	}
	return self;
}

- (id<UICalendarSelectionMultiDateDelegate>)delegate { return _delegate; }
- (NSArray<NSDateComponents *> *)selectedDates { return _selectedDates; }
- (void)setSelectedDates:(NSArray<NSDateComponents *> *)selectedDates { _selectedDates = [selectedDates copy] ?: @[]; }
- (void)setSelectedDates:(NSArray<NSDateComponents *> *)selectedDates animated:(BOOL)animated { self.selectedDates = selectedDates; }

@end

@implementation UICalendarSelectionWeekOfYear {
	__weak id<UICalendarSelectionWeekOfYearDelegate> _delegate;
}

- (instancetype)initWithDelegate:(id<UICalendarSelectionWeekOfYearDelegate>)delegate
{
	if ((self = [super init]))
		_delegate = delegate;
	return self;
}

- (id<UICalendarSelectionWeekOfYearDelegate>)delegate { return _delegate; }
- (void)setSelectedWeekOfYear:(NSDateComponents *)week animated:(BOOL)animated { self.selectedWeekOfYear = week; }

@end

@implementation UICalendarViewDecoration {
	UIImage *_image;
	UIColor *_color;
	UICalendarViewDecorationSize _size;
	UIView * (^_provider)(void);
}

- (instancetype)init
{
	return [self initWithImage:nil color:nil size:UICalendarViewDecorationSizeMedium];
}

- (instancetype)initWithImage:(UIImage *)image color:(UIColor *)color size:(UICalendarViewDecorationSize)size
{
	if ((self = [super init])) {
		_image = image;
		_color = color;
		_size = size;
	}
	return self;
}

- (instancetype)initWithCustomViewProvider:(UIView * (^)(void))provider
{
	if ((self = [self init]))
		_provider = [provider copy];
	return self;
}

+ (instancetype)decorationWithColor:(UIColor *)color size:(UICalendarViewDecorationSize)size
{
	return [[self alloc] initWithImage:nil color:color size:size];
}

+ (instancetype)decorationWithImage:(UIImage *)image
{
	return [[self alloc] initWithImage:image color:nil size:UICalendarViewDecorationSizeMedium];
}

+ (instancetype)decorationWithImage:(UIImage *)image color:(UIColor *)color size:(UICalendarViewDecorationSize)size
{
	return [[self alloc] initWithImage:image color:color size:size];
}

+ (instancetype)decorationWithCustomViewProvider:(UIView * (^)(void))provider
{
	return [[self alloc] initWithCustomViewProvider:provider];
}

@end

@implementation UICalendarView {
	NSLocale *_locale;
	NSCalendar *_calendar;
	NSDateInterval *_availableDateRange;
	NSDateComponents *_visibleDateComponents;
}

- (NSLocale *)locale { return _locale ?: [NSLocale currentLocale]; }
- (void)setLocale:(NSLocale *)locale { _locale = locale; }
- (NSCalendar *)calendar { return _calendar ?: [NSCalendar currentCalendar]; }
- (void)setCalendar:(NSCalendar *)calendar { _calendar = [calendar copy]; }

- (NSDateInterval *)availableDateRange
{
	return _availableDateRange
	    ?: [[NSDateInterval alloc] initWithStartDate:[NSDate distantPast] endDate:[NSDate distantFuture]];
}

- (void)setAvailableDateRange:(NSDateInterval *)range { _availableDateRange = [range copy]; }

/* The month shown; it starts as the current one. */
- (NSDateComponents *)visibleDateComponents
{
	if (_visibleDateComponents != nil)
		return _visibleDateComponents;
	return [self.calendar components:NSCalendarUnitEra | NSCalendarUnitYear | NSCalendarUnitMonth
	                        fromDate:[NSDate date]];
}

- (void)setVisibleDateComponents:(NSDateComponents *)components { [self setVisibleDateComponents:components animated:NO]; }

- (void)setVisibleDateComponents:(NSDateComponents *)components animated:(BOOL)animated
{
	NSDateComponents *previous = self.visibleDateComponents;
	_visibleDateComponents = [components copy];
	if ([self.delegate respondsToSelector:@selector(calendarView:didChangeVisibleDateComponentsFrom:)])
		[self.delegate calendarView:self didChangeVisibleDateComponentsFrom:previous];
}

- (void)reloadDecorationsForDateComponents:(NSArray<NSDateComponents *> *)dates animated:(BOOL)animated {}

@end
