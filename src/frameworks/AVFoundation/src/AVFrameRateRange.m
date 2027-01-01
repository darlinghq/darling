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

#import <AVFoundation/AVFrameRateRange.h>
#import <darling-stub-forwarding.h>
#import "camera/DarlingCameraBackend.h"

@implementation AVFrameRateRange

+ (AVFrameRateRange *)darling_rangeWithMinFrameRate:(int32_t)minimum maxFrameRate:(int32_t)maximum
{
	AVFrameRateRange *range = [[self alloc] init];
	range->_maxFrameDuration = CMTimeMake(1, minimum);
	range->_minFrameDuration = CMTimeMake(1, maximum);
	return [range autorelease];
}

- (CMTime)minFrameDuration { return _minFrameDuration; }
- (CMTime)maxFrameDuration { return _maxFrameDuration; }
- (Float64)minFrameRate { return 1 / CMTimeGetSeconds(_maxFrameDuration); }
- (Float64)maxFrameRate { return 1 / CMTimeGetSeconds(_minFrameDuration); }

- (NSString *)description
{
	return [NSString stringWithFormat: @"<%@: %p %.2f - %.2f fps>", [self class], self, [self minFrameRate], [self maxFrameRate]];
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
