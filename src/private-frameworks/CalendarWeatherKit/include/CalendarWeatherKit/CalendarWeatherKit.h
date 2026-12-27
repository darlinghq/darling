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
CALENDARWEATHERKIT_EXPORT extern NSString * const WMLocationCodingWoeid;
CALENDARWEATHERKIT_EXPORT extern NSString * const WMWeatherDataCodingConditionCode;
CALENDARWEATHERKIT_EXPORT extern NSString * const WMWeatherDataCodingConditionLocalizedString;
CALENDARWEATHERKIT_EXPORT extern NSString * const WMWeatherDataCodingCreationDate;
CALENDARWEATHERKIT_EXPORT extern NSString * const WMWeatherDataCodingImageLargeURL;
CALENDARWEATHERKIT_EXPORT extern NSString * const WMWeatherDataCodingImageSmallURL;
CALENDARWEATHERKIT_EXPORT extern NSString * const WMWeatherDataCodingLocationLatitude;
CALENDARWEATHERKIT_EXPORT extern NSString * const WMWeatherDataCodingLocationLongitude;
CALENDARWEATHERKIT_EXPORT extern NSString * const WMWeatherDataCodingLocationObject;
CALENDARWEATHERKIT_EXPORT extern NSString * const WMWeatherDataCodingNaturalLanguageStringCelsius;
CALENDARWEATHERKIT_EXPORT extern NSString * const WMWeatherDataCodingNaturalLanguageStringFahrenheit;
CALENDARWEATHERKIT_EXPORT extern NSString * const WMWeatherDataCodingRepresentedDate;
CALENDARWEATHERKIT_EXPORT extern NSString * const WMWeatherDataCodingTemperatureCelsius;
CALENDARWEATHERKIT_EXPORT extern NSString * const WMWeatherDataCodingTemperatureHighCelsius;
CALENDARWEATHERKIT_EXPORT extern NSString * const WMWeatherDataCodingTemperatureHighColor;
CALENDARWEATHERKIT_EXPORT extern NSString * const WMWeatherDataCodingTemperatureLowCelsius;
CALENDARWEATHERKIT_EXPORT extern NSString * const WMWeatherDataCodingTemperatureLowColor;
CALENDARWEATHERKIT_EXPORT extern NSString * const WMWeatherDataCodingWeatherDataType;

CALENDARWEATHERKIT_EXPORT @interface WMLogSubsystem : NSObject @end
CALENDARWEATHERKIT_EXPORT @interface WMObject : NSObject @end
CALENDARWEATHERKIT_EXPORT @interface WMTypes : NSObject @end
CALENDARWEATHERKIT_EXPORT @interface WMWeatherStore : NSObject @end
CALENDARWEATHERKIT_EXPORT @interface WMLocation : WMObject @end
CALENDARWEATHERKIT_EXPORT @interface WMWeatherData : WMObject @end

#endif
