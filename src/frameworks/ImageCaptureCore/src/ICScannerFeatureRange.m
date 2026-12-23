/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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

#import "ICScannerPrivate.h"
#import <darling-stub-forwarding.h>

@implementation ICScannerFeatureRange

@synthesize currentValue = _currentValue;
@synthesize defaultValue = _defaultValue;
@synthesize minValue = _minValue;
@synthesize maxValue = _maxValue;
@synthesize stepSize = _stepSize;

- (instancetype)initWithName:(NSString *)name title:(NSString *)title range:(ICScannerRange *)range
{
    if ((self = [super init])) {
        _type = ICScannerFeatureTypeRange;
        _internalName = [name copy];
        _humanReadableName = [title copy];
        _currentValue = _defaultValue = range->current;
        _minValue = range->minimum;
        _maxValue = range->maximum;
        _stepSize = range->step;
    }
    return self;
}

- (void)setCurrentValue:(CGFloat)value
{
    _currentValue = value < _minValue ? _minValue : value > _maxValue ? _maxValue : value;
}

// Members of the public class that are not implemented answer through the placeholder forwarding.
- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
