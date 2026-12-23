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

#import <Vision/VNImageBasedRequest.h>

@implementation VNImageBasedRequest

@synthesize regionOfInterest = _regionOfInterest;

- (instancetype)initWithCompletionHandler:(VNRequestCompletionHandler)completionHandler
{
    if ((self = [super initWithCompletionHandler: completionHandler])) {
        _regionOfInterest = CGRectMake(0, 0, 1, 1);
    }
    return self;
}

- (id)copyWithZone:(NSZone *)zone
{
    VNImageBasedRequest *copy = [super copyWithZone: zone];
    if (copy) {
        copy->_regionOfInterest = _regionOfInterest;
    }
    return copy;
}

@end
