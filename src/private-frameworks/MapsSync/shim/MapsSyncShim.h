// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#ifndef DARLING_MAPSSYNC_SHIM_H
#define DARLING_MAPSSYNC_SHIM_H

#import <Foundation/Foundation.h>
#include <stdint.h>

NS_ASSUME_NONNULL_BEGIN

// GUESS: minimal GeoServices declarations referenced by MapsSync Swift APIs.
@protocol GEOMapItem <NSObject>
@end

@interface GEOMapItemStorage : NSObject
@end

// GUESS: bitmask type for CollectionPlaceItem.type (rawValue width matches MapsSync Int16 enums).
typedef NS_OPTIONS(int16_t, CollectionPlaceItemType) {
	CollectionPlaceItemTypeNone = 0,
	CollectionPlaceItemTypePlace = 1 << 0,
	CollectionPlaceItemTypeDroppedPin = 1 << 1,
	CollectionPlaceItemTypeTransitStation = 1 << 2,
};

// GUESS: bitmask type for Visit.visitClassification (Visit.init takes Int16).
typedef NS_OPTIONS(int16_t, VisitClassification) {
	VisitClassificationUnknown = 0,
	VisitClassificationHome = 1 << 0,
	VisitClassificationWork = 1 << 1,
	VisitClassificationFrequent = 1 << 2,
};

NS_ASSUME_NONNULL_END

#endif
