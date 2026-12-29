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

#import "MKMapItemRequestPlace.h"
#import "MKRequestState.h"

// Test: tests/src/mapkit_map_items.m
@implementation MKMapItemRequest

@synthesize mapItemIdentifier = _mapItemIdentifier, cancelled = _cancelled, loading = _loading, _place = _place;

- (instancetype)initWithMapItemIdentifier:(MKMapItemIdentifier *)identifier
{
    if ((self = [super init]))
        _mapItemIdentifier = [identifier copy];
    return self;
}

- (instancetype)initWithPlace:(id)place mapItem:(MKMapItem *)mapItem
{
    if ((self = [super init]))
    {
        _place = [place retain];
        _mapItem = [mapItem retain];
    }
    return self;
}

- (void)dealloc
{
    [_mapItemIdentifier release];
    [_place release];
    [_mapItem release];
    [super dealloc];
}

- (void)getMapItemWithCompletionHandler:(void (^)(MKMapItem *, NSError *))completionHandler
{
    MKRequestFail(self, &_loading, &_cancelled, 4 /* MKErrorPlacemarkNotFound */, ^(NSError *error) {
        // Any other error is about the call, not about the place.
        BOOL found = _mapItem != nil && error.code == 4;
        completionHandler(found ? _mapItem : nil, found ? nil : error);
    });
}

- (void)cancel
{
    if (_loading)
        _cancelled = YES;
}

@end
