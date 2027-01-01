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

#import <MapKit/MKLocalPointsOfInterestRequest.h>
#import <MapKit/MKPointOfInterestFilter.h>

const CLLocationDistance MKPointsOfInterestRequestMaxRadius = 2000.0;

NSString *const MKAnnotationCalloutInfoDidChangeNotification = @"MKAnnotationCalloutInfoDidChangeNotification";

// A request made with a center and radius has the invalid region, and one made with a region has the invalid
// coordinate and a radius of zero.
@implementation MKLocalPointsOfInterestRequest

- (instancetype)initWithCenterCoordinate:(CLLocationCoordinate2D)coordinate radius:(CLLocationDistance)radius
{
    if (!(self = [super init]))
        return nil;
    _coordinate = coordinate;
    _radius = radius;
    _region = MKCoordinateRegionMake(kCLLocationCoordinate2DInvalid, MKCoordinateSpanMake(0, 0));
    return self;
}

- (instancetype)initWithCoordinateRegion:(MKCoordinateRegion)region
{
    if (!(self = [super init]))
        return nil;
    _coordinate = kCLLocationCoordinate2DInvalid;
    _region = region;
    return self;
}

- (void)dealloc
{
    [_pointOfInterestFilter release];
    [super dealloc];
}

- (CLLocationCoordinate2D)coordinate
{
    return _coordinate;
}

- (CLLocationDistance)radius
{
    return _radius;
}

- (MKCoordinateRegion)region
{
    return _region;
}

- (MKPointOfInterestFilter *)pointOfInterestFilter
{
    return _pointOfInterestFilter;
}

- (void)setPointOfInterestFilter:(MKPointOfInterestFilter *)filter
{
    filter = [filter copy];
    [_pointOfInterestFilter release];
    _pointOfInterestFilter = filter;
}

- (id)copyWithZone:(NSZone *)zone
{
    MKLocalPointsOfInterestRequest *copy = [[[self class] allocWithZone:zone] init];
    copy->_coordinate = _coordinate;
    copy->_radius = _radius;
    copy->_region = _region;
    copy->_pointOfInterestFilter = [_pointOfInterestFilter copy];
    return copy;
}

@end
