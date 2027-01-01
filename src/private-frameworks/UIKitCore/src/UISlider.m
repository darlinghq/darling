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
/* A horizontal slider.  Dragging anywhere in the control moves the thumb to
 * the pointer.  The ticks of a track configuration are not drawn. */
#import "UIKitPrivate.h"
#import "UIKitCoreAppearancePrivate.h"
#import "UIKitNibCoding.h"

/* The thumb and track of a Mac Catalyst slider on macOS 27.3.  GUESS: on iOS the same; not measured. */
static const CGSize thumbSize = { 37, 24 };
static const CGFloat trackHeight = 6, sliderHeight = 34;

@implementation UISlider {
	float _value, _minimum, _maximum;
	BOOL _discrete;
	UIImage *_minimumImage, *_maximumImage;
	UIColor *_minimumColor, *_maximumColor, *_thumbColor;
	NSMutableDictionary<NSNumber *, UIImage *> *_thumbImages;
	UISliderTrackConfiguration *_track;
	BOOL _choosing;
}

static BOOL allowsUnsupportedMacIdiomBehavior;
+ (void)_setAllowsUnsupportedMacIdiomBehavior:(BOOL)allows { allowsUnsupportedMacIdiomBehavior = allows; }
+ (BOOL)_allowsUnsupportedMacIdiomBehavior { return allowsUnsupportedMacIdiomBehavior; }

- (void)_sliderInit
{
	_maximum = 1;
	[self setOpaque:NO];
	[self setContentMode:UIViewContentModeRedraw];
}

- (instancetype)initWithFrame:(CGRect)frame
{
	if (CGRectIsEmpty(frame))
		frame.size = CGSizeMake(100, sliderHeight);
	if ((self = [super initWithFrame:frame]))
		[self _sliderInit];
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder]))
		[self _sliderInit];
	if (self != nil)
		UINibDecodeSlider(self, coder);
	return self;
}

- (float)value { return _value; }
- (void)setValue:(float)value { [self setValue:value animated:NO]; }
- (void)setValue:(float)value animated:(BOOL)animated
{
	value = fminf(fmaxf(value, _minimum), _maximum);
	/* As on macOS, a value that does not change stays where it is, even between two ticks. */
	if (value != _value && !_choosing)
		value = [self _tickValueNearest:value];
	_value = [self _enabledValue:value];
	[self setNeedsDisplay];
}

/* The positions of a track configuration are fractions of the track. */
- (float)_valueAt:(float)position
{
	return position >= 1 ? _maximum : fminf(_minimum + position * (_maximum - _minimum), _maximum);
}

- (BOOL)_takesTicksOnly { return _track.allowsTickValuesOnly && [_track.ticks count] != 0; }

/* Halfway between two ticks, the lower one. */
- (float)_tickValueNearest:(float)value
{
	if (![self _takesTicksOnly])
		return value;
	float nearest = INFINITY;
	for (UISliderTick *tick in _track.ticks) {
		float candidate = [self _valueAt:tick.position], distance = fabsf(candidate - value);
		if (distance < fabsf(nearest - value) || (distance == fabsf(nearest - value) && candidate < nearest))
			nearest = candidate;
	}
	return nearest;
}

/* As on macOS, a value below the enabled range can be set.  _chooseValue: keeps a person from choosing one. */
- (float)_enabledValue:(float)value
{
	return _track != nil ? fminf(value, [self _valueAt:_track.maximumEnabledValue]) : value;
}

- (void)_chooseValue:(float)value
{
	/* The bounds can lie between ticks, so setValue: must not move the result to a tick again. */
	value = [self _enabledValue:[self _tickValueNearest:value]];
	if (_track != nil)
		value = fmaxf(value, [self _valueAt:_track.minimumEnabledValue]);
	_choosing = YES;
	[self setValue:value animated:NO];
	_choosing = NO;
}

/* A tenth of the range, or to the next tick. */
- (void)_stepValue:(float)direction
{
	/* From below the enabled range, the only way is up. */
	if (direction < 0 && _track != nil && _value <= [self _valueAt:_track.minimumEnabledValue])
		return;
	float next = _value + direction * (_maximum - _minimum) / 10;
	if ([self _takesTicksOnly]) {
		float distance = INFINITY;
		next = _value;
		for (UISliderTick *tick in _track.ticks) {
			float candidate = [self _valueAt:tick.position], ahead = (candidate - _value) * direction;
			if (ahead > 0 && ahead < distance) {
				distance = ahead;
				next = candidate;
			}
		}
	}
	if (next != _value)
		[self _chooseValue:next];
}

- (UISliderTrackConfiguration *)trackConfiguration { return [_track copy]; }
- (void)setTrackConfiguration:(UISliderTrackConfiguration *)configuration
{
	_track = [configuration copy];
	_value = [self _enabledValue:_value];
	[self setNeedsDisplay];
}

/* A limit that passes the other one moves it too; the value stays inside. */
- (float)minimumValue { return _minimum; }
- (void)setMinimumValue:(float)minimum
{
	_minimum = minimum;
	if (_maximum < minimum)
		_maximum = minimum;
	[self setValue:_value];
}
- (float)maximumValue { return _maximum; }
- (void)setMaximumValue:(float)maximum
{
	_maximum = maximum;
	if (_minimum > maximum)
		_minimum = maximum;
	[self setValue:_value];
}

- (BOOL)isContinuous { return !_discrete; }
- (void)setContinuous:(BOOL)continuous { _discrete = !continuous; }
- (UIImage *)minimumValueImage { return _minimumImage; }
- (void)setMinimumValueImage:(UIImage *)image { _minimumImage = image; [self setNeedsDisplay]; }
- (UIImage *)maximumValueImage { return _maximumImage; }
- (void)setMaximumValueImage:(UIImage *)image { _maximumImage = image; [self setNeedsDisplay]; }
- (UIColor *)minimumTrackTintColor { return _minimumColor; }
- (void)setMinimumTrackTintColor:(UIColor *)color { _minimumColor = color; [self setNeedsDisplay]; }
- (UIColor *)maximumTrackTintColor { return _maximumColor; }
- (void)setMaximumTrackTintColor:(UIColor *)color { _maximumColor = color; [self setNeedsDisplay]; }
- (UIColor *)thumbTintColor { return _thumbColor; }
- (void)setThumbTintColor:(UIColor *)color { _thumbColor = color; [self setNeedsDisplay]; }

- (void)setThumbImage:(UIImage *)image forState:(UIControlState)state
{
	if (_thumbImages == nil)
		_thumbImages = [NSMutableDictionary dictionary];
	if (image != nil)
		_thumbImages[@(state)] = image;
	else
		[_thumbImages removeObjectForKey:@(state)];
	[self setNeedsDisplay];
}

- (UIImage *)thumbImageForState:(UIControlState)state
{
	return _thumbImages[@(state)] ?: _thumbImages[@(UIControlStateNormal)];
}

- (CGSize)intrinsicContentSize { return CGSizeMake(UIViewNoIntrinsicMetric, sliderHeight); }
- (CGSize)sizeThatFits:(CGSize)size { return CGSizeMake([self bounds].size.width, sliderHeight); }

- (CGRect)trackRectForBounds:(CGRect)bounds
{
	CGFloat left = _minimumImage != nil ? [_minimumImage size].width + 8 : 0;
	CGFloat right = _maximumImage != nil ? [_maximumImage size].width + 8 : 0;
	return CGRectMake(bounds.origin.x + left, floor(CGRectGetMidY(bounds) - trackHeight / 2), MAX(0, bounds.size.width - left - right), trackHeight);
}

- (CGRect)thumbRectForBounds:(CGRect)bounds trackRect:(CGRect)track value:(float)value
{
	CGFloat fraction = _maximum > _minimum ? (value - _minimum) / (_maximum - _minimum) : 0;
	CGFloat x = track.origin.x + round(fraction * MAX(0, track.size.width - thumbSize.width));
	return CGRectMake(x, CGRectGetMidY(track) - thumbSize.height / 2, thumbSize.width, thumbSize.height);
}

- (void)tintColorDidChange { [super tintColorDidChange]; [self setNeedsDisplay]; }
- (void)setEnabled:(BOOL)enabled { [super setEnabled:enabled]; [self setNeedsDisplay]; }

- (void)drawRect:(CGRect)rect
{
	CGRect bounds = [self bounds];
	CGRect track = [self trackRectForBounds:bounds];
	CGRect thumb = [self thumbRectForBounds:bounds trackRect:track value:_value];
	CGFloat alpha = [self isEnabled] ? 1 : 0.5;
	[(_maximumColor ?: [UIColor systemFillColor]) setFill];
	[[UIBezierPath bezierPathWithRoundedRect:track cornerRadius:trackHeight / 2] fillWithBlendMode:kCGBlendModeNormal alpha:alpha];
	CGRect filled = track;
	filled.size.width = MAX(0, CGRectGetMidX(thumb) - track.origin.x);
	[(_minimumColor ?: [self tintColor]) setFill];
	[[UIBezierPath bezierPathWithRoundedRect:filled cornerRadius:trackHeight / 2] fillWithBlendMode:kCGBlendModeNormal alpha:alpha];
	[_minimumImage drawInRect:CGRectMake(bounds.origin.x, CGRectGetMidY(bounds) - [_minimumImage size].height / 2,
	                                     [_minimumImage size].width, [_minimumImage size].height)];
	[_maximumImage drawInRect:CGRectMake(CGRectGetMaxX(bounds) - [_maximumImage size].width,
	                                     CGRectGetMidY(bounds) - [_maximumImage size].height / 2,
	                                     [_maximumImage size].width, [_maximumImage size].height)];
	UIImage *image = [self thumbImageForState:[self state]];
	if (image != nil) {
		CGSize size = [image size];
		[image drawInRect:CGRectMake(CGRectGetMidX(thumb) - size.width / 2, CGRectGetMidY(thumb) - size.height / 2,
		                             size.width, size.height)];
		return;
	}
	UIBezierPath *circle = [UIBezierPath bezierPathWithRoundedRect:CGRectInset(thumb, 0.5, 0.5) cornerRadius:thumbSize.height / 2];
	[(_thumbColor ?: [UIColor whiteColor]) setFill];
	[circle fillWithBlendMode:kCGBlendModeNormal alpha:alpha];
	[[UIColor separatorColor] setStroke];
	[circle stroke];
}

- (void)_trackTouch:(UITouch *)touch
{
	CGRect track = [self trackRectForBounds:[self bounds]];
	CGFloat travel = track.size.width - thumbSize.width;
	if (travel <= 0)
		return;
	CGFloat fraction = ([touch locationInView:self].x - track.origin.x - thumbSize.width / 2) / travel;
	float old = _value;
	[self _chooseValue:[self _valueAt:MIN(MAX(fraction, 0), 1)]];
	if (_value != old && !_discrete)
		[self sendActionsForControlEvents:UIControlEventValueChanged];
}

- (BOOL)beginTrackingWithTouch:(UITouch *)touch withEvent:(UIEvent *)event
{
	[self _trackTouch:touch];
	return YES;
}

- (BOOL)continueTrackingWithTouch:(UITouch *)touch withEvent:(UIEvent *)event
{
	[self _trackTouch:touch];
	return YES;
}

/* A slider that is not continuous reports the value once, when released. */
- (void)endTrackingWithTouch:(UITouch *)touch withEvent:(UIEvent *)event
{
	if (touch != nil)
		[self _trackTouch:touch];
	if (_discrete)
		[self sendActionsForControlEvents:UIControlEventValueChanged];
}

@end
