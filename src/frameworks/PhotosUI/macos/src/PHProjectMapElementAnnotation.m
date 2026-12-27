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

#import "PHProjectMapElementAnnotation.h"

@implementation PHProjectMapElementAnnotation

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    if ((self = [super init])) {
        _coordinate.latitude = [coder decodeDoubleForKey:@"latitude"];
        _coordinate.longitude = [coder decodeDoubleForKey:@"longitude"];
        _title = [coder decodeObjectOfClass:NSString.class forKey:@"title"];
        _subtitle = [coder decodeObjectOfClass:NSString.class forKey:@"subtitle"];
    }
    return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    [coder encodeDouble:_coordinate.latitude forKey:@"latitude"];
    [coder encodeDouble:_coordinate.longitude forKey:@"longitude"];
    [coder encodeObject:_title forKey:@"title"];
    [coder encodeObject:_subtitle forKey:@"subtitle"];
}

@end
