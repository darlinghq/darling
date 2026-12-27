// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#ifndef GEO_EXPORT_H
#define GEO_EXPORT_H

#import <Foundation/Foundation.h>
#include <math.h>

#define GEO_EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

typedef struct { double latitude, longitude; } GEOCoordinate;
typedef struct { double latitude, longitude, altitude; } GEOCoordinate3D;
typedef struct { GEOCoordinate center; double latitudeDelta, longitudeDelta; } GEOCoordinateRegion;
typedef struct { double x, y; } GEOMapPoint;
typedef struct { double x, y, z; } GEOMapPoint3D;
typedef struct { double x, y, width, height; } GEOMapRect;

// A place on a line: the point with this index, and how far it is to the next one, from 0 to 1.
typedef struct { uint32_t index; float offset; } GEOPolylineCoordinate;

#endif
