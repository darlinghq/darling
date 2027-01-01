/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel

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

#import <AVFoundation/AVCaptureAudioChannel.h>
#import <darling-stub-forwarding.h>
#import <objc/runtime.h>
#import <math.h>

static char averageKey, peakKey, volumeKey, enabledKey;

@implementation AVCaptureAudioChannel

// GUESS: a channel with no measured samples reads as silence.
- (float)averagePowerLevel
{
	NSNumber *value = objc_getAssociatedObject(self, &averageKey);
	return value ? [value floatValue] : -160;
}

- (float)peakHoldLevel
{
	NSNumber *value = objc_getAssociatedObject(self, &peakKey);
	return value ? [value floatValue] : -160;
}

- (void)darling_setAverage:(float)average peak:(float)peak
{
	objc_setAssociatedObject(self, &averageKey, [NSNumber numberWithFloat: average], OBJC_ASSOCIATION_RETAIN);
	objc_setAssociatedObject(self, &peakKey, [NSNumber numberWithFloat: peak], OBJC_ASSOCIATION_RETAIN);
}

- (float)volume
{
	NSNumber *value = objc_getAssociatedObject(self, &volumeKey);
	return value ? [value floatValue] : 1;
}

- (void)setVolume:(float)volume
{
	if (!isfinite(volume) || volume < 0 || volume > 1)
		[NSException raise: NSInvalidArgumentException format: @"Audio channel volume must be between 0 and 1"];
	objc_setAssociatedObject(self, &volumeKey, [NSNumber numberWithFloat: volume], OBJC_ASSOCIATION_RETAIN);
}

- (BOOL)isEnabled
{
	NSNumber *value = objc_getAssociatedObject(self, &enabledKey);
	return value ? [value boolValue] : YES;
}

- (void)setEnabled:(BOOL)enabled
{
	objc_setAssociatedObject(self, &enabledKey, [NSNumber numberWithBool: enabled], OBJC_ASSOCIATION_RETAIN);
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
