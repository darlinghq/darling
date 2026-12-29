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

#ifndef _MKGeometry_H_
#define _MKGeometry_H_

#import <Foundation/Foundation.h>
#import <CoreLocation/CLLocation.h>
#include <math.h>

#ifdef __cplusplus
extern "C" {
#endif

// The size of a map region in degrees of latitude and longitude.
// QUIRK: MKCoordinateSpan and MKCoordinateRegion are unnamed struct typedefs, so their type encodings are
// {?=dd} and {?={CLLocationCoordinate2D=dd}{?=dd}} (CLLocationCoordinate2D itself is a named struct); the
// Swift overlay compares NSValue encodings against these. Not documented. Evidence: black-box observation
// on macOS 26.7.3 x86_64 (tier 2). Test: test_quirk_span_encoding_is_anonymous_struct in
// tests/src/mapkit_geometry_nsvalue.m
typedef struct
{
    CLLocationDegrees latitudeDelta;
    CLLocationDegrees longitudeDelta;
} MKCoordinateSpan;

// A region of the map: its center coordinate and the span around it.
typedef struct
{
    CLLocationCoordinate2D center;
    MKCoordinateSpan span;
} MKCoordinateRegion;

static inline MKCoordinateSpan MKCoordinateSpanMake(CLLocationDegrees latitudeDelta, CLLocationDegrees longitudeDelta)
{
    MKCoordinateSpan span;
    span.latitudeDelta = latitudeDelta;
    span.longitudeDelta = longitudeDelta;
    return span;
}

static inline MKCoordinateRegion MKCoordinateRegionMake(CLLocationCoordinate2D centerCoordinate, MKCoordinateSpan span)
{
    MKCoordinateRegion region;
    region.center = centerCoordinate;
    region.span = span;
    return region;
}

// A point, size and rectangle on the two-dimensional map projection.
typedef struct {
    double x;
    double y;
} MKMapPoint;

typedef struct {
    double width;
    double height;
} MKMapSize;

typedef struct {
    MKMapPoint origin;
    MKMapSize size;
} MKMapRect;

// The Swift names are those of the public documentation.
FOUNDATION_EXPORT const MKMapSize MKMapSizeWorld NS_SWIFT_NAME(MKMapSize.world);
FOUNDATION_EXPORT const MKMapRect MKMapRectWorld NS_SWIFT_NAME(MKMapRect.world);
FOUNDATION_EXPORT const MKMapRect MKMapRectNull NS_SWIFT_NAME(MKMapRect.null);

static inline MKMapPoint MKMapPointMake(double x, double y)
{
    MKMapPoint point = { x, y };
    return point;
}

static inline MKMapSize MKMapSizeMake(double width, double height)
{
    MKMapSize size = { width, height };
    return size;
}

NS_SWIFT_NAME(MKMapRect.init(x:y:width:height:))
static inline MKMapRect MKMapRectMake(double x, double y, double width, double height)
{
    MKMapRect rect = { { x, y }, { width, height } };
    return rect;
}

NS_SWIFT_NAME(getter:MKMapRect.isNull(self:))
static inline BOOL MKMapRectIsNull(MKMapRect rect)
{
    return isinf(rect.origin.x) || isinf(rect.origin.y);
}

// The rectangle that MKMapRectContainsPoint tests includes all of its edges.
FOUNDATION_EXPORT BOOL MKMapRectContainsPoint(MKMapRect rect, MKMapPoint point) NS_SWIFT_NAME(MKMapRect.contains(self:_:));
FOUNDATION_EXPORT BOOL MKMapRectContainsRect(MKMapRect rect1, MKMapRect rect2) NS_SWIFT_NAME(MKMapRect.contains(self:_:));
FOUNDATION_EXPORT BOOL MKMapRectIntersectsRect(MKMapRect rect1, MKMapRect rect2) NS_SWIFT_NAME(MKMapRect.intersects(self:_:));
FOUNDATION_EXPORT MKMapRect MKMapRectUnion(MKMapRect rect1, MKMapRect rect2) NS_SWIFT_NAME(MKMapRect.union(self:_:));
FOUNDATION_EXPORT MKMapRect MKMapRectIntersection(MKMapRect rect1, MKMapRect rect2) NS_SWIFT_NAME(MKMapRect.intersection(self:_:));
FOUNDATION_EXPORT MKMapRect MKMapRectInset(MKMapRect rect, double dx, double dy) NS_SWIFT_NAME(MKMapRect.insetBy(self:dx:dy:));
FOUNDATION_EXPORT MKMapRect MKMapRectOffset(MKMapRect rect, double dx, double dy) NS_SWIFT_NAME(MKMapRect.offsetBy(self:dx:dy:));
FOUNDATION_EXPORT void MKMapRectDivide(MKMapRect rect, MKMapRect *slice, MKMapRect *remainder, double amount, CGRectEdge edge);
FOUNDATION_EXPORT BOOL MKMapRectSpans180thMeridian(MKMapRect rect) NS_SWIFT_NAME(getter:MKMapRect.spans180thMeridian(self:));
FOUNDATION_EXPORT MKMapRect MKMapRectRemainder(MKMapRect rect) NS_SWIFT_NAME(getter:MKMapRect.remainder(self:));

FOUNDATION_EXPORT MKMapPoint MKMapPointForCoordinate(CLLocationCoordinate2D coordinate) NS_SWIFT_NAME(MKMapPoint.init(_:));
FOUNDATION_EXPORT CLLocationCoordinate2D MKCoordinateForMapPoint(MKMapPoint mapPoint) NS_SWIFT_NAME(getter:MKMapPoint.coordinate(self:));
FOUNDATION_EXPORT MKCoordinateRegion MKCoordinateRegionForMapRect(MKMapRect rect) NS_SWIFT_NAME(MKCoordinateRegion.init(_:));
FOUNDATION_EXPORT MKCoordinateRegion MKCoordinateRegionMakeWithDistance(CLLocationCoordinate2D centerCoordinate, CLLocationDistance latitudinalMeters, CLLocationDistance longitudinalMeters) NS_SWIFT_NAME(MKCoordinateRegion.init(center:latitudinalMeters:longitudinalMeters:));
FOUNDATION_EXPORT CLLocationDistance MKMetersPerMapPointAtLatitude(CLLocationDegrees latitude);
FOUNDATION_EXPORT double MKMapPointsPerMeterAtLatitude(CLLocationDegrees latitude);
FOUNDATION_EXPORT CLLocationDistance MKMetersBetweenMapPoints(MKMapPoint a, MKMapPoint b) NS_SWIFT_NAME(MKMapPoint.distance(self:to:));

NS_SWIFT_NAME(getter:MKMapRect.minX(self:))
static inline double MKMapRectGetMinX(MKMapRect rect) { return rect.origin.x; }
NS_SWIFT_NAME(getter:MKMapRect.minY(self:))
static inline double MKMapRectGetMinY(MKMapRect rect) { return rect.origin.y; }
NS_SWIFT_NAME(getter:MKMapRect.midX(self:))
static inline double MKMapRectGetMidX(MKMapRect rect) { return rect.origin.x + rect.size.width / 2.0; }
NS_SWIFT_NAME(getter:MKMapRect.midY(self:))
static inline double MKMapRectGetMidY(MKMapRect rect) { return rect.origin.y + rect.size.height / 2.0; }
NS_SWIFT_NAME(getter:MKMapRect.maxX(self:))
static inline double MKMapRectGetMaxX(MKMapRect rect) { return rect.origin.x + rect.size.width; }
NS_SWIFT_NAME(getter:MKMapRect.maxY(self:))
static inline double MKMapRectGetMaxY(MKMapRect rect) { return rect.origin.y + rect.size.height; }
NS_SWIFT_NAME(getter:MKMapRect.width(self:))
static inline double MKMapRectGetWidth(MKMapRect rect) { return rect.size.width; }
NS_SWIFT_NAME(getter:MKMapRect.height(self:))
static inline double MKMapRectGetHeight(MKMapRect rect) { return rect.size.height; }
static inline BOOL MKMapPointEqualToPoint(MKMapPoint point1, MKMapPoint point2) { return point1.x == point2.x && point1.y == point2.y; }
static inline BOOL MKMapSizeEqualToSize(MKMapSize size1, MKMapSize size2) { return size1.width == size2.width && size1.height == size2.height; }
static inline BOOL MKMapRectEqualToRect(MKMapRect rect1, MKMapRect rect2) { return MKMapPointEqualToPoint(rect1.origin, rect2.origin) && MKMapSizeEqualToSize(rect1.size, rect2.size); }
NS_SWIFT_NAME(getter:MKMapRect.isEmpty(self:))
static inline BOOL MKMapRectIsEmpty(MKMapRect rect) { return MKMapRectIsNull(rect) || rect.size.width == 0.0 || rect.size.height == 0.0; }

#ifdef __cplusplus
}
#endif

NS_ASSUME_NONNULL_BEGIN

@interface NSValue (MKGeometryAdditions)

+ (instancetype)valueWithMKCoordinate:(CLLocationCoordinate2D)coordinate;
+ (instancetype)valueWithMKCoordinateSpan:(MKCoordinateSpan)span;
@property (readonly) CLLocationCoordinate2D MKCoordinateValue;
@property (readonly) MKCoordinateSpan MKCoordinateSpanValue;

@end

NS_ASSUME_NONNULL_END

#endif
