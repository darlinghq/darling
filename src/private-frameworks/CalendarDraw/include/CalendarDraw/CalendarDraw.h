/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef CALENDARDRAW_H
#define CALENDARDRAW_H

#import <Foundation/Foundation.h>

#ifndef CALENDARDRAW_EXPORT
#define CALENDARDRAW_EXPORT __attribute__((visibility("default")))
#endif

/* GUESS from the name: signature and value. */
CALENDARDRAW_EXPORT CGFloat CalUICalendarOccurrenceItemDefaultFontSize(void);

/* GUESS: signatures unknown. */
CALENDARDRAW_EXPORT void *CalCGColorConvertToRGBCopy(void);
CALENDARDRAW_EXPORT void *CalCGColorSpaceGetRGB(void);
CALENDARDRAW_EXPORT void *CalUICurrentContext(void);
CALENDARDRAW_EXPORT void *CalUIImageScaleForUserRect(void);
CALENDARDRAW_EXPORT void *CalUIUseiPadStyle(void);
CALENDARDRAW_EXPORT void *CalendarTileGetTentativeDotColor(void);
CALENDARDRAW_EXPORT void *CalendarUIBundle(void);
CALENDARDRAW_EXPORT void *CreateBackgroundImage(void);
CALENDARDRAW_EXPORT void *CreateCalendarDotImageInContext(void);
CALENDARDRAW_EXPORT void *GetRGBAComponents(void);
CALENDARDRAW_EXPORT void *colorNeedsTransform(void);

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
