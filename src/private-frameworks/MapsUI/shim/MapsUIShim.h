// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#ifndef DARLING_MAPSUI_SHIM_H
#define DARLING_MAPSUI_SHIM_H

#import <CoreGraphics/CGGeometry.h>
#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

// GUESS: layout item protocol imported by MapsUI.EdgeLayout.
@protocol MULayoutItem <NSObject>
@end

typedef NS_OPTIONS(NSUInteger, NSDirectionalRectEdge) {
	NSDirectionalRectEdgeNone = 0,
	NSDirectionalRectEdgeTop = 1UL << 0,
	NSDirectionalRectEdgeLeading = 1UL << 1,
	NSDirectionalRectEdgeBottom = 1UL << 2,
	NSDirectionalRectEdgeTrailing = 1UL << 3,
	NSDirectionalRectEdgeAll = NSDirectionalRectEdgeTop | NSDirectionalRectEdgeLeading |
		NSDirectionalRectEdgeBottom | NSDirectionalRectEdgeTrailing,
};

typedef struct NSDirectionalEdgeInsets {
	CGFloat top;
	CGFloat leading;
	CGFloat bottom;
	CGFloat trailing;
} NSDirectionalEdgeInsets;

// GUESS: C enum definitions for GeoServices analytics action/target codes.
typedef enum GEOUIAction : int {
	GEOUIActionUnknown = 0,
} GEOUIAction;

typedef enum GEOUITarget : int {
	GEOUITargetUnknown = 0,
} GEOUITarget;

// GUESS: minimal GeoServices protocol/class forward declarations for RNGEOConversions.
@protocol GEOMapItem <NSObject>
@end

@interface GEOAPUserSessionSnapshot : NSObject
@end

NS_ASSUME_NONNULL_END

#endif
