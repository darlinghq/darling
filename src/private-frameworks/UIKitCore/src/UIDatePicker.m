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
/* A compact date picker: the formatted date and a stepper that moves it by one
 * day, or by minuteInterval in the time modes. */
#import "UIKitPrivate.h"
#import "UIKitCoreAppearancePrivate.h"
#import "UIKitNibCoding.h"

@implementation UIDatePicker {
	UIDatePickerMode _mode;
	NSDate *_date, *_minimum, *_maximum;
	NSLocale *_locale;
	NSCalendar *_calendar;
	NSTimeZone *_timeZone;
	NSTimeInterval _countDown;
	NSInteger _minuteInterval;
	UIDatePickerStyle _preferredStyle;
	UILabel *_label;
	UIStepper *_stepper;
}

- (void)_datePickerInit
{
	_mode = UIDatePickerModeDateAndTime;
	_date = [NSDate date];
	_minuteInterval = 1;
	_label = [[UILabel alloc] initWithFrame:CGRectZero];
	[_label setTextColor:[UIColor labelColor]];
	_stepper = [[UIStepper alloc] initWithFrame:CGRectZero];
	[_stepper setMinimumValue:-1e9];
	[_stepper setMaximumValue:1e9];
	[_stepper addTarget:self action:@selector(_stepped:) forControlEvents:UIControlEventValueChanged];
	[self addSubview:_label];
	[self addSubview:_stepper];
	[self _update];
}

- (instancetype)initWithFrame:(CGRect)frame
{
	if ((self = [super initWithFrame:frame])) {
		[self _datePickerInit];
		if (CGRectIsEmpty(frame))
			[self sizeToFit];
	}
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder]))
		[self _datePickerInit];
	if (self != nil)
		UINibDecodeDatePicker(self, coder);
	return self;
}

- (void)_update
{
	NSString *text;
	if (_mode == UIDatePickerModeCountDownTimer) {
		NSInteger minutes = (NSInteger)_countDown / 60;
		text = [NSString stringWithFormat:@"%ld:%02ld", (long)(minutes / 60), (long)(minutes % 60)];
	} else {
		NSDateFormatter *formatter = [[NSDateFormatter alloc] init];
		[formatter setLocale:[self locale]];
		[formatter setCalendar:[self calendar]];
		if (_timeZone != nil)
			[formatter setTimeZone:_timeZone];
		[formatter setDateStyle:_mode == UIDatePickerModeTime ? NSDateFormatterNoStyle : NSDateFormatterMediumStyle];
		[formatter setTimeStyle:_mode == UIDatePickerModeDate ? NSDateFormatterNoStyle : NSDateFormatterShortStyle];
		text = [formatter stringFromDate:_date];
	}
	[_label setText:text];
	[self invalidateIntrinsicContentSize];
	[self setNeedsLayout];
}

- (NSDate *)_clamped:(NSDate *)date
{
	/* Limits that contradict each other are ignored. */
	if (_minimum != nil && _maximum != nil && [_minimum compare:_maximum] == NSOrderedDescending)
		return date;
	if (_minimum != nil && [date compare:_minimum] == NSOrderedAscending)
		return _minimum;
	if (_maximum != nil && [date compare:_maximum] == NSOrderedDescending)
		return _maximum;
	return date;
}

- (void)_stepped:(UIStepper *)stepper
{
	int direction = [stepper value] > 0 ? 1 : -1;
	[stepper setValue:0];
	if (_mode == UIDatePickerModeCountDownTimer) {
		[self setCountDownDuration:MAX(0, _countDown + direction * _minuteInterval * 60)];
	} else {
		NSDateComponents *step = [[NSDateComponents alloc] init];
		if (_mode == UIDatePickerModeDate)
			[step setDay:direction];
		else
			[step setMinute:direction * _minuteInterval];
		NSDate *next = [[self calendar] dateByAddingComponents:step toDate:_date options:0];
		[self setDate:next animated:YES];
	}
	[self sendActionsForControlEvents:UIControlEventValueChanged];
}

- (UIDatePickerMode)datePickerMode { return _mode; }
- (void)setDatePickerMode:(UIDatePickerMode)mode { _mode = mode; [self _update]; }
- (NSDate *)date { return _date; }
- (void)setDate:(NSDate *)date { [self setDate:date animated:NO]; }
- (void)setDate:(NSDate *)date animated:(BOOL)animated
{
	_date = [self _clamped:date ?: [NSDate date]];
	[self _update];
}
- (NSDate *)minimumDate { return _minimum; }
- (void)setMinimumDate:(NSDate *)date { _minimum = date; [self setDate:_date]; }
- (NSDate *)maximumDate { return _maximum; }
- (void)setMaximumDate:(NSDate *)date { _maximum = date; [self setDate:_date]; }
- (NSLocale *)locale { return _locale ?: [NSLocale currentLocale]; }
- (void)setLocale:(NSLocale *)locale { _locale = locale; [self _update]; }
- (NSCalendar *)calendar
{
	NSCalendar *calendar = [_calendar ?: [NSCalendar currentCalendar] copy];
	if (_timeZone != nil)
		[calendar setTimeZone:_timeZone];
	return calendar;
}
- (void)setCalendar:(NSCalendar *)calendar { _calendar = [calendar copy]; [self _update]; }
- (NSTimeZone *)timeZone { return _timeZone; }
- (void)setTimeZone:(NSTimeZone *)timeZone { _timeZone = timeZone; [self _update]; }
- (NSTimeInterval)countDownDuration { return _countDown; }
- (void)setCountDownDuration:(NSTimeInterval)duration { _countDown = duration; [self _update]; }
- (NSInteger)minuteInterval { return _minuteInterval; }
/* The interval divides 60 and is at most 30; other values are ignored. */
- (void)setMinuteInterval:(NSInteger)interval
{
	if (interval >= 1 && interval <= 30 && 60 % interval == 0)
		_minuteInterval = interval;
}
- (UIDatePickerStyle)preferredDatePickerStyle { return _preferredStyle; }
- (void)setPreferredDatePickerStyle:(UIDatePickerStyle)style { _preferredStyle = style; }
/* Only the compact presentation exists. */
- (UIDatePickerStyle)datePickerStyle { return UIDatePickerStyleCompact; }

- (CGSize)intrinsicContentSize
{
	CGSize label = [_label intrinsicContentSize], stepper = [_stepper intrinsicContentSize];
	return CGSizeMake(label.width + 8 + stepper.width, MAX(label.height, stepper.height));
}
- (CGSize)sizeThatFits:(CGSize)size { return [self intrinsicContentSize]; }

- (void)layoutSubviews
{
	[super layoutSubviews];
	CGRect bounds = [self bounds];
	CGSize label = [_label intrinsicContentSize], stepper = [_stepper intrinsicContentSize];
	[_label setFrame:CGRectMake(bounds.origin.x, floor(CGRectGetMidY(bounds) - label.height / 2), label.width, label.height)];
	[_stepper setFrame:CGRectMake(CGRectGetMaxX(bounds) - stepper.width, floor(CGRectGetMidY(bounds) - stepper.height / 2),
	                              stepper.width, stepper.height)];
}

@end
