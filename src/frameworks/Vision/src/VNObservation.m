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

#import <Vision/VNObservation.h>

// The keys are our own: archives are not exchangeable with macOS.
static NSString * const kUUIDKey = @"VNUUID";
static NSString * const kConfidenceKey = @"VNConfidence";
static NSString * const kRequestRevisionKey = @"VNRequestRevision";

@implementation VNObservation

@synthesize uuid = _uuid;
@synthesize confidence = _confidence;
@synthesize requestRevision = _requestRevision;

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (instancetype)init
{
    if ((self = [super init])) {
        _uuid = [[NSUUID alloc] init];
        // GUESS: 1.0 is documented for observations that give confidence no meaning. GUESS: _requestRevision stays 0,
        // which is VNRequestRevisionUnspecified (macOS SDK, Vision/VNRequest.h).
        _confidence = 1.0f;
    }
    return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    if ((self = [super init])) {
        _uuid = [[coder decodeObjectOfClass: [NSUUID class] forKey: kUUIDKey] retain];
        if (![_uuid isKindOfClass: [NSUUID class]]) {
            [self release];
            return nil;
        }
        _confidence = [coder decodeFloatForKey: kConfidenceKey];
        _requestRevision = [coder decodeIntegerForKey: kRequestRevisionKey];
    }
    return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    [coder encodeObject: _uuid forKey: kUUIDKey];
    [coder encodeFloat: _confidence forKey: kConfidenceKey];
    [coder encodeInteger: _requestRevision forKey: kRequestRevisionKey];
}

// GUESS: observations cannot be changed, so a copy is the same object.
- (id)copyWithZone:(NSZone *)zone
{
    return [self retain];
}

- (void)dealloc
{
    [_uuid release];
    [super dealloc];
}

// Zero means no time range; nothing here assigns one.
- (CMTimeRange)timeRange
{
    return kCMTimeRangeZero;
}

@end
