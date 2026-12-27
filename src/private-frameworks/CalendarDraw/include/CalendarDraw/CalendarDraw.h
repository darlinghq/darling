/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef CALENDARDRAW_H
#define CALENDARDRAW_H

#import <Foundation/Foundation.h>

#ifndef CALENDARDRAW_EXPORT
#define CALENDARDRAW_EXPORT __attribute__((visibility("default")))
#endif

CALENDARDRAW_EXPORT @interface CalDrawColorKey : NSObject @end
CALENDARDRAW_EXPORT @interface CalDrawColorUtils : NSObject @end
CALENDARDRAW_EXPORT @interface CalDrawImageCache : NSObject @end
CALENDARDRAW_EXPORT @interface CalDrawImageRendering : NSObject @end
CALENDARDRAW_EXPORT @interface CalDrawLogSubsystem : NSObject @end
CALENDARDRAW_EXPORT @interface CalDrawOccurrence : NSObject @end
CALENDARDRAW_EXPORT @interface CalDrawOccurrenceColor : NSObject @end
CALENDARDRAW_EXPORT @interface CalDrawOccurrenceColorImage : NSObject @end
CALENDARDRAW_EXPORT @interface CalDrawTileOptions : NSObject @end
CALENDARDRAW_EXPORT @interface CalDrawMonthOccurrence : CalDrawOccurrence @end

#endif
