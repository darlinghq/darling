// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// The formulas are the usual ones; which one and with which constants was found by comparing them with the results of
// macOS 26.7.3 (PROVENANCE.md, tests/src/geoservices.m).

#import "GEOExport.h"

static const double worldSize = 268435456; // 2^28 map points around the world
static const double earthRadius = 6367000;

static double radians(double degrees) { return degrees * M_PI / 180; }

// The Mercator projection, which ends at 85 degrees here. A place that does not exist is at -1, -1.
GEO_EXPORT GEOMapPoint GEOMapPointForCoordinate(GEOCoordinate coordinate)
{
	if (!(fabs(coordinate.latitude) <= 90 && fabs(coordinate.longitude) <= 180)) return (GEOMapPoint){ -1, -1 };
	double sine = sin(radians(fmax(-85, fmin(85, coordinate.latitude))));
	return (GEOMapPoint){ (coordinate.longitude + 180) / 360 * worldSize,
		(0.5 - log((1 + sine) / (1 - sine)) / (4 * M_PI)) * worldSize };
}

GEO_EXPORT GEOMapPoint3D GEOMapPoint3DForCoordinate(GEOCoordinate3D coordinate)
{
	GEOMapPoint point = GEOMapPointForCoordinate((GEOCoordinate){ coordinate.latitude, coordinate.longitude });
	return (GEOMapPoint3D){ point.x, point.y, coordinate.altitude };
}

// In meters, on a sphere (haversine formula).
GEO_EXPORT double GEOCalculateDistance(GEOCoordinate from, GEOCoordinate to)
{
	double vertical = sin(radians(to.latitude - from.latitude) / 2), horizontal = sin(radians(to.longitude - from.longitude) / 2);
	double square = vertical * vertical + cos(radians(from.latitude)) * cos(radians(to.latitude)) * horizontal * horizontal;
	return 2 * earthRadius * asin(sqrt(square > 1 ? 1 : square));
}

// In degrees from north, from -180 to 180.
GEO_EXPORT double GEOBearingFromCoordinateToCoordinate(GEOCoordinate from, GEOCoordinate to)
{
	double a = radians(from.latitude), b = radians(to.latitude), turn = radians(to.longitude - from.longitude);
	// The usual cos(a) * sin(b) - sin(a) * cos(b) * cos(turn), written so that it is exactly 0 for equal points. With the
	// fused multiply-add of arm64 the usual form can be just below 0 there, which makes the bearing 180.
	double half = sin(turn / 2);
	return atan2(sin(turn) * cos(b), sin(b - a) + 2 * sin(a) * cos(b) * half * half) * 180 / M_PI;
}

// From 0 up to 360.
GEO_EXPORT double GEOWrapAngleDegrees(double angle)
{
	double rest = fmod(angle, 360);
	return rest < 0 ? rest + 360 : rest;
}

// The turn from B to A, from -180 to 180. Half a turn has the sign of the difference between the wrapped angles.
GEO_EXPORT double GEOAngleDifferenceDegrees(double a, double b)
{
	double turn = GEOWrapAngleDegrees(a) - GEOWrapAngleDegrees(b);
	return turn > 180 ? turn - 360 : turn < -180 ? turn + 360 : turn;
}

GEO_EXPORT GEOCoordinateRegion GEOCoordinateRegionMakeWithDistance(GEOCoordinate center, double vertical, double horizontal)
{
	double angle = radians(center.latitude);
	double metersPerLatitude = 111132.92 - 559.82 * cos(2 * angle) + 1.175 * cos(4 * angle) - 0.0023 * cos(6 * angle);
	double metersPerLongitude = 111412.84 * cos(angle) - 93.5 * cos(3 * angle) + 0.118 * cos(5 * angle);
	return (GEOCoordinateRegion){ center, vertical / metersPerLatitude, horizontal / metersPerLongitude };
}

// The rectangle has its center at the center of the region. Where one half would reach over the end of the map, both are cut.
GEO_EXPORT GEOMapRect GEOMapRectForCoordinateRegion(GEOCoordinateRegion region)
{
	double latitude = region.center.latitude, longitude = region.center.longitude;
	// macOS gives the null rectangle from 84.9999 degrees on, but not at 84.999.
	if (!(fabs(latitude) < 84.9999) || isnan(longitude + region.latitudeDelta + region.longitudeDelta))
		return (GEOMapRect){ INFINITY, INFINITY, 0, 0 };

	GEOMapPoint center = GEOMapPointForCoordinate(region.center);
	double top = GEOMapPointForCoordinate((GEOCoordinate){ 85, 0 }).y, half = fmin(center.y - top, worldSize - top - center.y);
	if (region.latitudeDelta < 180)
		half = fmin(half, asinh(tan(radians(region.latitudeDelta) / 2) / cos(radians(latitude))) * worldSize / (2 * M_PI));
	half = fmax(half, 0);
	return (GEOMapRect){ (longitude - region.longitudeDelta / 2 + 180) / 360 * worldSize, center.y - half,
		region.longitudeDelta / 360 * worldSize, 2 * half };
}

GEO_EXPORT BOOL GEOMapRectIsNull(GEOMapRect rect)
{
	return isinf(rect.x) || isinf(rect.y);
}

// The right and the lower edge do not belong to the rectangle.
GEO_EXPORT BOOL GEOMapRectContainsPoint(GEOMapRect rect, GEOMapPoint point)
{
	return point.x >= rect.x && point.x < rect.x + rect.width && point.y >= rect.y && point.y < rect.y + rect.height;
}

// Degrees are treated as if they were a plane.
GEO_EXPORT GEOCoordinate GEOClosestCoordinateOnLineSegmentFromCoordinate(GEOCoordinate start, GEOCoordinate end, GEOCoordinate from)
{
	double x = end.longitude - start.longitude, y = end.latitude - start.latitude, square = x * x + y * y;
	if (square == 0) return start;
	double part = ((from.longitude - start.longitude) * x + (from.latitude - start.latitude) * y) / square;
	if (part < 0) part = 0;
	if (part > 1) part = 1;
	return (GEOCoordinate){ start.latitude + part * y, start.longitude + part * x };
}

GEO_EXPORT BOOL GEOPolylineCoordinateIsValid(GEOPolylineCoordinate coordinate)
{
	return coordinate.offset >= 0;
}

GEO_EXPORT BOOL GEOPolylineCoordinateIsInvalid(GEOPolylineCoordinate coordinate)
{
	return !GEOPolylineCoordinateIsValid(coordinate);
}

// The end of a piece is the start of the next one.
GEO_EXPORT BOOL GEOPolylineCoordinateEqual(GEOPolylineCoordinate a, GEOPolylineCoordinate b)
{
	return (double)a.index + a.offset == (double)b.index + b.offset;
}

// QUIRK: macOS 26.7.3 compares the index first, so (1, 1.0) is before (2, 0.0) although they are equal
// (black-box observation, tier 2: run 52032226320 in PROVENANCE.md, tests/src/geoservices.m).
GEO_EXPORT BOOL GEOPolylineCoordinateIsABeforeB(GEOPolylineCoordinate a, GEOPolylineCoordinate b)
{
	return a.index != b.index ? a.index < b.index : a.offset < b.offset;
}

GEO_EXPORT NSString *GEOPolylineCoordinateAsFullString(GEOPolylineCoordinate coordinate)
{
	return [NSString stringWithFormat:@"%u, %.2f", coordinate.index, coordinate.offset];
}

// Minutes, hours and days, at most two of them. Started minutes count; hours are rounded when there are days, hours and minutes.
// The styles are those of NSDateComponentsFormatter, which gets only the units that are not 0 and so has nothing to round.
GEO_EXPORT NSString *GEOStringForDuration(double seconds, NSDateComponentsFormatterUnitsStyle style)
{
	if (!isfinite(seconds)) return nil;
	double minutes = ceil(seconds / 60), sign = minutes < 0 ? -1 : 1;
	minutes = fabs(minutes);
	if (minutes >= 1440 && fmod(minutes, 1440) >= 60 && fmod(minutes, 60) != 0) minutes = floor(minutes / 60 + 0.5) * 60;

	NSCalendarUnit units = 0;
	if (minutes >= 1440) units |= NSCalendarUnitDay;
	if (fmod(minutes, 1440) >= 60) units |= NSCalendarUnitHour;
	if (fmod(minutes, 60) != 0 || minutes == 0) units |= NSCalendarUnitMinute;
	if (style == NSDateComponentsFormatterUnitsStylePositional && (units == NSCalendarUnitHour || units == NSCalendarUnitMinute)) {
		double number = units == NSCalendarUnitHour ? minutes / 60 : minutes;
		return [NSNumberFormatter localizedStringFromNumber:@((NSInteger)(sign * number)) numberStyle:NSNumberFormatterNoStyle];
	}

	// Days have 24 hours here, also when the clocks change.
	NSCalendar *calendar = [[[NSCalendar alloc] initWithCalendarIdentifier:NSCalendarIdentifierGregorian] autorelease];
	[calendar setTimeZone:[NSTimeZone timeZoneForSecondsFromGMT:0]];
	[calendar setLocale:[NSLocale currentLocale]];
	NSDateComponentsFormatter *formatter = [[[NSDateComponentsFormatter alloc] init] autorelease];
	[formatter setCalendar:calendar];
	[formatter setAllowedUnits:units];
	[formatter setUnitsStyle:style];
	// GeoServices has no comma between the units, unlike the formatter: "1 hr 30 min".
	return [[formatter stringFromTimeInterval:sign * minutes * 60] stringByReplacingOccurrencesOfString:@", " withString:@" "];
}

GEO_EXPORT double GEOTransitDepartureNearFuturePeriod(void)
{
	return 5400;
}

// From half a minute ago until a minute from now.
GEO_EXPORT BOOL GEOTransitDepartureIsImminentDepartureTimeInterval(double seconds)
{
	return seconds > -30 && seconds < 60;
}

GEO_EXPORT BOOL GEOTransitDepartureIsNearFutureDepartureTimeInterval(double seconds)
{
	return seconds > 0 && seconds < GEOTransitDepartureNearFuturePeriod();
}

GEO_EXPORT NSString *GEOErrorDomain(void)
{
	return @"GEOErrorDomain";
}

GEO_EXPORT NSString *GEOURLWorldDefaultURLString(void)
{
	return @"https://configuration.ls.apple.com/config/defaults";
}

GEO_EXPORT NSString *GEOStringForError(NSInteger code)
{
	// Darling's own wording
	static NSString *const texts[] = {
		@"No error", @"The connection was interrupted", @"The request was stopped", @"Too many requests", @"There is no address to ask",
		@"The program lacks an entitlement", @"This is not possible here", @"The server reported a problem", @"Nothing was found",
		@"The network cannot be reached", @"The request is malformed", @"The response is malformed", @"A parameter is wrong",
		@"This is not possible in the current state", @"The country code is wrong", @"A service did not answer properly",
		@"A message could not be decoded", @"The database reported a problem", @"The file system reported a problem",
		@"The answer took too long", @"The work is still going on", @"The data has to be loaded again", @"This was closed already",
		@"A map data extension reported a problem", @"The content has another type than expected", @"There is too little free disk space",
		@"The device has to be unlocked once after the start", @"An active assertion forbids this",
		@"The data of client and server have different versions", @"The type of the signed resource is not known",
	};
	if (code <= 0 && code > -(NSInteger)(sizeof(texts) / sizeof(texts[0]))) return texts[-code];
	return [NSString stringWithFormat:@"Error %ld has no description", (long)code];
}

// Darling's own wording
GEO_EXPORT NSString *GEOStringForRequestCounterInfoResult(NSInteger result)
{
	switch (result) {
		case -2: return @"Not set";
		case -1: return @"Not valid";
		case 1: return @"Failed";
		case 2: return @"Took too long";
		case 3: return @"Slowed down";
		case 4: return @"Stopped";
		case 5: return @"Not for display";
		// QUIRK: macOS 26.7.3 also reports success for numbers that mean nothing
		// (black-box observation, tier 2: run 52032226320 in PROVENANCE.md, tests/src/geoservices.m).
		default: return @"Succeeded";
	}
}

GEO_EXPORT NSString *GEOTransitPaymentMethodTypeAsString(int32_t type)
{
	switch (type) {
		case 1: return @"PAYMENT_METHOD_TYPE_OPEN_LOOP";
		case 2: return @"PAYMENT_METHOD_TYPE_CLOSED_LOOP_DCI";
		case 3: return @"PAYMENT_METHOD_TYPE_CASH";
		case 4: return @"PAYMENT_METHOD_TYPE_CLOSED_LOOP_NON_DCI";
		default: return @"PAYMENT_METHOD_TYPE_UNKNOWN";
	}
}

// Two numbers in one register. The second one is only shown when the first one is not known.
typedef struct { int32_t kind, detail; } GEODataRequestKind;
GEO_EXPORT NSString *GEODataRequestKindAsString(GEODataRequestKind request)
{
	switch (request.kind) {
		case 1: return @"CurrentCountry";
		case 2: return @"SearchAttribution";
		case 3: return @"ResourceManifest";
		case 4: return @"ResourceData";
		case 5: return @"SearchAttributionData";
		case 6: return @"NetworkDefaults";
		case 15: return @"AnalyticsUpload";
		default: return [NSString stringWithFormat:@"Kind %d.%d", request.kind, request.detail];
	}
}

GEO_EXPORT BOOL NSIntegerIsValidFloorOrdinal(NSInteger ordinal)
{
	return ordinal >= INT32_MIN && ordinal < INT32_MAX;
}

// The largest number stands for no floor.
GEO_EXPORT int32_t GEOLocationFloorOrdinalFromNSInteger(NSInteger ordinal)
{
	return NSIntegerIsValidFloorOrdinal(ordinal) ? (int32_t)ordinal : INT32_MAX;
}

GEO_EXPORT NSInteger GEOResourceFilterScaleForScale(double scale)
{
	return scale > 1 ? 2 : 1;
}
