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

#import "GKInternal.h"

@implementation GKComponent

- (instancetype)init
{
    self = [super init];
    if (self != nil) {
        _entity = nil;
    }
    return self;
}

- (void)_gkSetEntity:(GKEntity *)entity
{
    _entity = entity;
}

- (GKEntity *)entity
{
    return _entity;
}

- (void)updateWithDeltaTime:(NSTimeInterval)seconds
{
    (void)seconds;
}

- (void)didAddToEntity
{
}

- (void)willRemoveFromEntity
{
}

- (id)copyWithZone:(NSZone *)zone
{
    return [[[self class] allocWithZone:zone] init];
}

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    (void)coder;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    (void)coder;
    return [self init];
}

@end
