/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef CALENDARWEATHERKIT_H
#define CALENDARWEATHERKIT_H

#import <Foundation/Foundation.h>

#ifndef CALENDARWEATHERKIT_EXPORT
#define CALENDARWEATHERKIT_EXPORT __attribute__((visibility("default")))
#endif

CALENDARWEATHERKIT_EXPORT extern NSString * const WMLocationCodingCity;
CALENDARWEATHERKIT_EXPORT extern NSString * const WMLocationCodingCountry;
CALENDARWEATHERKIT_EXPORT extern NSString * const WMLocationCodingCountryAbbreviation;
CALENDARWEATHERKIT_EXPORT extern NSString * const WMLocationCodingCounty;
CALENDARWEATHERKIT_EXPORT extern NSString * const WMLocationCodingCreationDate;
CALENDARWEATHERKIT_EXPORT extern NSString * const WMLocationCodingGeoLocation;
CALENDARWEATHERKIT_EXPORT extern NSString * const WMLocationCodingGeoLocationLat;
CALENDARWEATHERKIT_EXPORT extern NSString * const WMLocationCodingGeoLocationLong;
CALENDARWEATHERKIT_EXPORT extern NSString * const WMLocationCodingLocationID;
CALENDARWEATHERKIT_EXPORT extern NSString * const WMLocationCodingState;
CALENDARWEATHERKIT_EXPORT extern NSString * const WMLocationCodingStateAbbreviation;
CALENDARWEATHERKIT_EXPORT extern NSString * const WMLocationCodingTimeZone;

CALENDARWEATHERKIT_EXPORT @interface WMLogSubsystem : NSObject @end
CALENDARWEATHERKIT_EXPORT @interface WMObject : NSObject @end
CALENDARWEATHERKIT_EXPORT @interface WMTypes : NSObject @end
CALENDARWEATHERKIT_EXPORT @interface WMWeatherStore : NSObject @end
CALENDARWEATHERKIT_EXPORT @interface WMLocation : WMObject @end
CALENDARWEATHERKIT_EXPORT @interface WMWeatherData : WMObject @end

#endif
