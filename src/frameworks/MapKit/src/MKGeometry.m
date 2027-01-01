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

#include <math.h>
#include <stdlib.h>
#include <string.h>

// Reads a struct of the given size out of the value. A value that holds fewer bytes than the struct
// (a different type) fills the leading part only, so the read never runs past the value's storage.
static void MKGetValueBytes(NSValue *value, void *buffer, NSUInteger size)
{
    NSUInteger storedSize = 0;
    NSGetSizeAndAlignment([value objCType], &storedSize, NULL);
    if (storedSize >= size)
    {
        [value getValue:buffer];
        return;
    }
    memset(buffer, 0, size);
    if (storedSize > 0)
    {
        void *temp = malloc(storedSize);
        [value getValue:temp];
        memcpy(buffer, temp, storedSize);
        free(temp);
    }
}

// The projection maps the world to a square of 2^28 points on a side, with the origin at the top left.
const MKMapSize MKMapSizeWorld = { 268435456.0, 268435456.0 };
const MKMapRect MKMapRectWorld = { { 0.0, 0.0 }, { 268435456.0, 268435456.0 } };
// A null rectangle has an infinite origin, as CGRectNull does.
const MKMapRect MKMapRectNull = { { INFINITY, INFINITY }, { 0.0, 0.0 } };

// The WGS 84 ellipsoid.
static const double DarlingEarthRadius = 6378137.0;
static const double DarlingEccentricitySquared = 0.0066943799901413165;

static double DarlingRadians(double degrees) { return degrees * M_PI / 180.0; }
static double DarlingDegrees(double radians) { return radians * 180.0 / M_PI; }

// The radius of the ellipsoid's curve along a meridian, and across it.
static double DarlingMeridianRadius(double latitude)
{
    double s = sin(DarlingRadians(latitude));
    return DarlingEarthRadius * (1.0 - DarlingEccentricitySquared) / pow(1.0 - DarlingEccentricitySquared * s * s, 1.5);
}

static double DarlingNormalRadius(double latitude)
{
    double s = sin(DarlingRadians(latitude));
    return DarlingEarthRadius / sqrt(1.0 - DarlingEccentricitySquared * s * s);
}

// A spherical Mercator projection.
// QUIRK: latitudes stop at 85 degrees, although the square of the world reaches 85.0511, and a coordinate that is not
// valid gives the point -1, -1.
// Tier 2 (black-box), macOS 26.7.3, tests/src/mapkit_geometry.m.
MKMapPoint MKMapPointForCoordinate(CLLocationCoordinate2D coordinate)
{
    if (!CLLocationCoordinate2DIsValid(coordinate))
        return MKMapPointMake(-1.0, -1.0);
    double latitude = fmax(-85.0, fmin(85.0, coordinate.latitude)), world = MKMapSizeWorld.width;
    return MKMapPointMake((coordinate.longitude + 180.0) / 360.0 * world,
                          world / 2.0 - world / (2.0 * M_PI) * atanh(sin(DarlingRadians(latitude))));
}

// A point east or west of the world is one on the other side of it.
CLLocationCoordinate2D MKCoordinateForMapPoint(MKMapPoint point)
{
    double world = MKMapSizeWorld.width, x = point.x;
    if (x < 0.0 || x > world)
        x -= floor(x / world) * world;
    return CLLocationCoordinate2DMake(DarlingDegrees(asin(tanh((world / 2.0 - point.y) * 2.0 * M_PI / world))),
                                      x / world * 360.0 - 180.0);
}

// The center is the middle on the map, not the middle of the latitudes.
MKCoordinateRegion MKCoordinateRegionForMapRect(MKMapRect rect)
{
    CLLocationCoordinate2D center = MKCoordinateForMapPoint(MKMapPointMake(MKMapRectGetMidX(rect), MKMapRectGetMidY(rect)));
    double north = MKCoordinateForMapPoint(rect.origin).latitude;
    double south = MKCoordinateForMapPoint(MKMapPointMake(rect.origin.x, MKMapRectGetMaxY(rect))).latitude;
    return MKCoordinateRegionMake(center, MKCoordinateSpanMake(north - south, rect.size.width / MKMapSizeWorld.width * 360.0));
}

MKCoordinateRegion MKCoordinateRegionMakeWithDistance(CLLocationCoordinate2D center, CLLocationDistance latitudinalMeters, CLLocationDistance longitudinalMeters)
{
    double parallel = DarlingNormalRadius(center.latitude) * cos(DarlingRadians(center.latitude));
    return MKCoordinateRegionMake(center, MKCoordinateSpanMake(DarlingDegrees(latitudinalMeters / DarlingMeridianRadius(center.latitude)),
                                                               DarlingDegrees(longitudinalMeters / parallel)));
}

// Within 0.1 % of macOS 26.7.3 up to 80 degrees. Beyond that macOS gives values that do not follow the latitude.
CLLocationDistance MKMetersPerMapPointAtLatitude(CLLocationDegrees latitude)
{
    return DarlingMeridianRadius(latitude) * cos(DarlingRadians(latitude)) * 2.0 * M_PI / MKMapSizeWorld.width;
}

double MKMapPointsPerMeterAtLatitude(CLLocationDegrees latitude)
{
    return 1.0 / MKMetersPerMapPointAtLatitude(latitude);
}

// QUIRK: the way along a great circle of a sphere whose radius depends on the latitude of the first point, so the way back
// can have another length.
// Tier 2 (black-box), macOS 26.7.3, tests/src/mapkit_geometry.m.
CLLocationDistance MKMetersBetweenMapPoints(MKMapPoint a, MKMapPoint b)
{
    CLLocationCoordinate2D from = MKCoordinateForMapPoint(a), to = MKCoordinateForMapPoint(b);
    double lat1 = DarlingRadians(from.latitude), lat2 = DarlingRadians(to.latitude);
    double dy = sin((lat2 - lat1) / 2.0), dx = sin(DarlingRadians(to.longitude - from.longitude) / 2.0);
    double radius = 6378160.0 - 21000.0 * fabs(sin(lat1));
    return 2.0 * radius * asin(fmin(1.0, sqrt(dy * dy + cos(lat1) * cos(lat2) * dx * dx)));
}

BOOL MKMapRectContainsPoint(MKMapRect rect, MKMapPoint point)
{
    return point.x >= rect.origin.x && point.x <= MKMapRectGetMaxX(rect) && point.y >= rect.origin.y && point.y <= MKMapRectGetMaxY(rect);
}

// QUIRK: every rectangle contains the null rectangle.
// Tier 2 (black-box), macOS 26.7.3, tests/src/mapkit_geometry.m.
BOOL MKMapRectContainsRect(MKMapRect rect1, MKMapRect rect2)
{
    if (MKMapRectIsNull(rect2))
        return YES;
    return MKMapRectContainsPoint(rect1, rect2.origin) && MKMapRectContainsPoint(rect1, MKMapPointMake(MKMapRectGetMaxX(rect2), MKMapRectGetMaxY(rect2)));
}

MKMapRect MKMapRectIntersection(MKMapRect rect1, MKMapRect rect2)
{
    if (MKMapRectIsNull(rect1) || MKMapRectIsNull(rect2))
        return MKMapRectNull;
    double x = fmax(rect1.origin.x, rect2.origin.x), y = fmax(rect1.origin.y, rect2.origin.y);
    double width = fmin(MKMapRectGetMaxX(rect1), MKMapRectGetMaxX(rect2)) - x;
    double height = fmin(MKMapRectGetMaxY(rect1), MKMapRectGetMaxY(rect2)) - y;
    return width < 0.0 || height < 0.0 ? MKMapRectNull : MKMapRectMake(x, y, width, height);
}

// Rectangles that only touch do not intersect.
// Tier 2 (black-box), macOS 26.7.3, tests/src/mapkit_geometry.m.
BOOL MKMapRectIntersectsRect(MKMapRect rect1, MKMapRect rect2)
{
    return !MKMapRectIsNull(rect1) && !MKMapRectIsNull(rect2) && rect1.origin.x < MKMapRectGetMaxX(rect2) && rect2.origin.x < MKMapRectGetMaxX(rect1) &&
           rect1.origin.y < MKMapRectGetMaxY(rect2) && rect2.origin.y < MKMapRectGetMaxY(rect1);
}

MKMapRect MKMapRectUnion(MKMapRect rect1, MKMapRect rect2)
{
    if (MKMapRectIsNull(rect1))
        return rect2;
    if (MKMapRectIsNull(rect2))
        return rect1;
    double x = fmin(rect1.origin.x, rect2.origin.x), y = fmin(rect1.origin.y, rect2.origin.y);
    return MKMapRectMake(x, y, fmax(MKMapRectGetMaxX(rect1), MKMapRectGetMaxX(rect2)) - x,
                         fmax(MKMapRectGetMaxY(rect1), MKMapRectGetMaxY(rect2)) - y);
}

// Unlike a CGRect, a rectangle that is made smaller than nothing does not become the null rectangle.
MKMapRect MKMapRectInset(MKMapRect rect, double dx, double dy)
{
    return MKMapRectMake(rect.origin.x + dx, rect.origin.y + dy, rect.size.width - 2.0 * dx, rect.size.height - 2.0 * dy);
}

MKMapRect MKMapRectOffset(MKMapRect rect, double dx, double dy)
{
    return MKMapRectMake(rect.origin.x + dx, rect.origin.y + dy, rect.size.width, rect.size.height);
}

// GUESS: an amount outside the rectangle is cut to its size, as CGRectDivide does.
void MKMapRectDivide(MKMapRect rect, MKMapRect *slice, MKMapRect *remainder, double amount, CGRectEdge edge)
{
    MKMapRect first = rect, rest = rect;
    if (edge == CGRectMinXEdge || edge == CGRectMaxXEdge)
    {
        amount = fmax(0.0, fmin(amount, rect.size.width));
        first.size.width = amount;
        rest.size.width -= amount;
        if (edge == CGRectMinXEdge) rest.origin.x += amount; else first.origin.x += rest.size.width;
    }
    else
    {
        amount = fmax(0.0, fmin(amount, rect.size.height));
        first.size.height = amount;
        rest.size.height -= amount;
        if (edge == CGRectMinYEdge) rest.origin.y += amount; else first.origin.y += rest.size.height;
    }
    if (slice != NULL) *slice = first;
    if (remainder != NULL) *remainder = rest;
}

BOOL MKMapRectSpans180thMeridian(MKMapRect rect)
{
    return !MKMapRectIsNull(rect) && (rect.origin.x < 0.0 || MKMapRectGetMaxX(rect) > MKMapSizeWorld.width);
}

// The part of the rectangle beyond the 180th meridian, moved to the other side of the world.
MKMapRect MKMapRectRemainder(MKMapRect rect)
{
    double world = MKMapSizeWorld.width;
    if (!MKMapRectSpans180thMeridian(rect))
        return MKMapRectNull;
    if (rect.origin.x < 0.0)
        return MKMapRectMake(rect.origin.x + world, rect.origin.y, fmin(-rect.origin.x, rect.size.width), rect.size.height);
    double x = fmax(rect.origin.x, world);
    return MKMapRectMake(x - world, rect.origin.y, MKMapRectGetMaxX(rect) - x, rect.size.height);
}

@implementation NSValue (MKGeometryAdditions)

+ (NSValue *)valueWithMKCoordinate:(CLLocationCoordinate2D)coordinate
{
    return [NSValue valueWithBytes:&coordinate objCType:@encode(CLLocationCoordinate2D)];
}

+ (NSValue *)valueWithMKCoordinateSpan:(MKCoordinateSpan)span
{
    return [NSValue valueWithBytes:&span objCType:@encode(MKCoordinateSpan)];
}

- (CLLocationCoordinate2D)MKCoordinateValue
{
    CLLocationCoordinate2D coordinate;
    MKGetValueBytes(self, &coordinate, sizeof(coordinate));
    return coordinate;
}

- (MKCoordinateSpan)MKCoordinateSpanValue
{
    MKCoordinateSpan span;
    MKGetValueBytes(self, &span, sizeof(span));
    return span;
}

@end
