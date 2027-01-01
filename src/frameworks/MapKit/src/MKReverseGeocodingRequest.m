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

#import <MapKit/MKReverseGeocodingRequest.h>
#import "MKRequestState.h"

// Test: tests/src/mapkit_map_items.m
@implementation MKReverseGeocodingRequest

@synthesize location = _location, preferredLocale = _preferredLocale, cancelled = _cancelled, loading = _loading;

- (instancetype)initWithLocation:(CLLocation *)location
{
    if ((self = [super init]))
        _location = [location copy];
    return self;
}

- (void)dealloc
{
    [_location release];
    [_preferredLocale release];
    [super dealloc];
}

- (void)getMapItemsWithCompletionHandler:(void (^)(NSArray<MKMapItem *> *, NSError *))completionHandler
{
    MKRequestFail(self, &_loading, &_cancelled, 1 /* MKErrorUnknown */, ^(NSError *error) { completionHandler(nil, error); });
}

- (void)cancel
{
    if (_loading)
        _cancelled = YES;
}

@end
