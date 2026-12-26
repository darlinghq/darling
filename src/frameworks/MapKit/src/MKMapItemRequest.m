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

#import <MapKit/MapKit.h>
#import <MapKit/MKMapItemRequest.h>

// Observed on macOS 26.7.3 without a network: a request answers on the main thread that it found nothing, and one that
// was cancelled while it runs never answers. Darling has no map service, so every request ends that way.
// Test: tests/src/mapkit_map_items.m
@implementation MKMapItemRequest

@synthesize mapItemIdentifier = _mapItemIdentifier, cancelled = _cancelled, loading = _loading;

- (instancetype)initWithMapItemIdentifier:(MKMapItemIdentifier *)identifier
{
    if ((self = [super init]))
        _mapItemIdentifier = [identifier copy];
    return self;
}

- (void)dealloc
{
    [_mapItemIdentifier release];
    [super dealloc];
}

- (void)getMapItemWithCompletionHandler:(void (^)(MKMapItem *, NSError *))completionHandler
{
    BOOL busy = _loading;
    _loading = YES;
    dispatch_async(dispatch_get_main_queue(), ^{
        if (_cancelled)
            return;
        if (!busy)
            _loading = NO;
        completionHandler(nil, [NSError errorWithDomain:MKErrorDomain code:busy ? 1 /* MKErrorUnknown */ : 4 /* MKErrorPlacemarkNotFound */ userInfo:nil]);
    });
}

- (void)cancel
{
    if (_loading)
        _cancelled = YES;
}

@end
