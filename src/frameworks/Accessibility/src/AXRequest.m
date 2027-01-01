/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

#import <Accessibility/AXRequest.h>

static NSString *const kAXRequestTechnologyKey = @"technology";

@implementation AXRequest

+ (AXRequest *)currentRequest
{
    return nil;
}

- (NSString *)technology
{
    return _technology;
}

- (id)copyWithZone:(NSZone *)zone
{
    AXRequest *copy = [[[self class] allocWithZone:zone] init];
    copy->_technology = [_technology copy];
    return copy;
}

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    [coder encodeObject:_technology forKey:kAXRequestTechnologyKey];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    self = [super init];
    if (self != nil) {
        // GUESS: an archive without a technology string is rejected.
        id technology = [coder decodeObjectOfClass:[NSString class] forKey:kAXRequestTechnologyKey];
        if (![technology isKindOfClass:[NSString class]]) {
            [self release];
            return nil;
        }
        _technology = [technology copy];
    }
    return self;
}

- (void)dealloc
{
    [_technology release];
    [super dealloc];
}

@end
