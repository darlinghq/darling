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
/* A pair of buttons, minus and plus, that change the value by stepValue; with
 * autorepeat they keep doing so while held. */
#import "UIKitPrivate.h"
#import "UIKitCoreAppearancePrivate.h"
#import "UIKitNibCoding.h"

static const CGSize stepperSize = { 94, 32 };
static const CGSize stepperIntrinsicSize = { 93, 32 };

@implementation UIStepper {
	double _value, _minimum, _maximum, _step;
	BOOL _discrete, _noAutorepeat, _wraps;
	double _valueAtTouch;
	int _direction;
	NSTimer *_timer;
}

- (void)_stepperInit
{
	_maximum = 100;
	_step = 1;
	[self setOpaque:NO];
	[self setContentMode:UIViewContentModeRedraw];
}

- (instancetype)initWithFrame:(CGRect)frame
{
	if ((self = [super initWithFrame:CGRectMake(frame.origin.x, frame.origin.y, stepperSize.width, stepperSize.height)]))
		[self _stepperInit];
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder]))
		[self _stepperInit];
	if (self != nil)
		UINibDecodeStepper(self, coder);
	return self;
}

- (void)dealloc { [_timer invalidate]; }

- (CGSize)intrinsicContentSize { return stepperIntrinsicSize; }
- (CGSize)sizeThatFits:(CGSize)size { return stepperIntrinsicSize; }

- (double)value { return _value; }
- (void)setValue:(double)value
{
	_value = fmin(fmax(value, _minimum), _maximum);
	[self setNeedsDisplay];
}
- (double)minimumValue { return _minimum; }
- (void)setMinimumValue:(double)minimum
{
	_minimum = minimum;
	if (_maximum < minimum)
		_maximum = minimum;
	[self setValue:_value];
}
- (double)maximumValue { return _maximum; }
- (void)setMaximumValue:(double)maximum
{
	_maximum = maximum;
	if (_minimum > maximum)
		_minimum = maximum;
	[self setValue:_value];
}
- (double)stepValue { return _step; }
- (void)setStepValue:(double)step
{
	if (step <= 0)
		[NSException raise:NSInvalidArgumentException format:@"stepValue must be greater than 0"];
	_step = step;
}
- (BOOL)isContinuous { return !_discrete; }
- (void)setContinuous:(BOOL)continuous { _discrete = !continuous; }
- (BOOL)autorepeat { return !_noAutorepeat; }
- (void)setAutorepeat:(BOOL)autorepeat { _noAutorepeat = !autorepeat; }
- (BOOL)wraps { return _wraps; }
- (void)setWraps:(BOOL)wraps { _wraps = wraps; [self setNeedsDisplay]; }

- (void)tintColorDidChange { [super tintColorDidChange]; [self setNeedsDisplay]; }

- (void)drawRect:(CGRect)rect
{
	CGRect bounds = [self bounds];
	[[UIColor tertiarySystemFillColor] setFill];
	[[UIBezierPath bezierPathWithRoundedRect:bounds cornerRadius:8] fill];
	CGFloat quarter = bounds.size.width / 4, midY = CGRectGetMidY(bounds);
	for (int side = -1; side <= 1; side += 2) {
		BOOL usable = [self isEnabled] && (_wraps || (side < 0 ? _value > _minimum : _value < _maximum));
		UIBezierPath *sign = [UIBezierPath bezierPath];
		CGFloat x = CGRectGetMidX(bounds) + side * quarter;
		[sign moveToPoint:CGPointMake(x - 7, midY)];
		[sign addLineToPoint:CGPointMake(x + 7, midY)];
		if (side > 0) {
			[sign moveToPoint:CGPointMake(x, midY - 7)];
			[sign addLineToPoint:CGPointMake(x, midY + 7)];
		}
		[sign setLineWidth:2];
		[[UIColor labelColor] setStroke];
		[sign strokeWithBlendMode:kCGBlendModeNormal alpha:usable ? 1 : 0.3];
	}
}

- (void)_step:(int)direction
{
	double next = _value + direction * _step;
	if (next > _maximum)
		next = _wraps ? _minimum : _maximum;
	else if (next < _minimum)
		next = _wraps ? _maximum : _minimum;
	if (next == _value)
		return;
	[self setValue:next];
	if (!_discrete)
		[self sendActionsForControlEvents:UIControlEventValueChanged];
}

- (void)_repeat:(NSTimer *)timer
{
	[self _step:_direction];
}

- (BOOL)beginTrackingWithTouch:(UITouch *)touch withEvent:(UIEvent *)event
{
	_direction = [touch locationInView:self].x < CGRectGetMidX([self bounds]) ? -1 : 1;
	_valueAtTouch = _value;
	[self _step:_direction];
	if (!_noAutorepeat) {
		__weak UIStepper *weakSelf = self;
		_timer = [NSTimer scheduledTimerWithTimeInterval:0.5 repeats:NO block:^(NSTimer *delay) {
			UIStepper *stepper = weakSelf;
			if (stepper != nil && [stepper isTracking])
				stepper->_timer = [NSTimer scheduledTimerWithTimeInterval:0.1 target:stepper
				                                                 selector:@selector(_repeat:) userInfo:nil repeats:YES];
		}];
	}
	return YES;
}

- (void)_stopRepeating
{
	[_timer invalidate];
	_timer = nil;
}

- (void)endTrackingWithTouch:(UITouch *)touch withEvent:(UIEvent *)event
{
	[self _stopRepeating];
	if (_discrete && _value != _valueAtTouch)
		[self sendActionsForControlEvents:UIControlEventValueChanged];
}

- (void)cancelTrackingWithEvent:(UIEvent *)event
{
	[self _stopRepeating];
}

@end
