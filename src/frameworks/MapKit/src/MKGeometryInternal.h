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

#import <MapKit/MKGeometry.h>

// The rectangle around the region's center that MKCoordinateRegionForMapRect turns into that region again. The latitudes
// of its edges are not equally far from the center, because the map stretches towards the poles.
// Tier 2 (black-box), macOS 26.7.3, tests/src/mapkit_geometry.m.
static inline MKMapRect DarlingMKMapRectForRegion(MKCoordinateRegion region)
{
    double world = MKMapSizeWorld.height, high = fmin(region.span.latitudeDelta, 179.99) * M_PI / 360.0;
    double latitude = fmax(-85.0, fmin(85.0, region.center.latitude)) * M_PI / 180.0;
    double height = fmin(world, world / M_PI * asinh(tan(high) / cos(latitude)));
    double width = region.span.longitudeDelta / 360.0 * MKMapSizeWorld.width;
    MKMapPoint center = MKMapPointForCoordinate(region.center);
    return MKMapRectMake(center.x - width / 2.0, center.y - height / 2.0, width, height);
}
