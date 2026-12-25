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

// Revision 1 is what macOS 26.7.3 answers to a program using the public API, as
// the current, the default (inherited) and the only supported revision.
+ (NSUInteger)currentRevision
{
    return 1;
}

+ (NSIndexSet *)supportedRevisions
{
    return [NSIndexSet indexSetWithIndex: 1];
}

// QUIRK: a region with a negative width or height is stored standardized. Not documented. Evidence:
// black-box observation on macOS 26.7.3 (tier 2). Test: tests/src/vision_image_request_handler.m
- (void)setRegionOfInterest:(CGRect)regionOfInterest
{
    _regionOfInterest = CGRectStandardize(regionOfInterest);
}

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
