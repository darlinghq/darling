/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <CalendarWeatherKit/CalendarWeatherKit.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "CalendarWeatherKit.m must be compiled with MRC (-fno-objc-arc)"
#endif

CALENDARWEATHERKIT_EXPORT NSString * const WMLocationCodingCity = @"WMLocationCodingCity";
CALENDARWEATHERKIT_EXPORT NSString * const WMLocationCodingCountry = @"WMLocationCodingCountry";
CALENDARWEATHERKIT_EXPORT NSString * const WMLocationCodingCountryAbbreviation = @"WMLocationCodingCountryAbbreviation";
CALENDARWEATHERKIT_EXPORT NSString * const WMLocationCodingCounty = @"WMLocationCodingCounty";
CALENDARWEATHERKIT_EXPORT NSString * const WMLocationCodingCreationDate = @"WMLocationCodingCreationDate";
CALENDARWEATHERKIT_EXPORT NSString * const WMLocationCodingGeoLocation = @"WMLocationCodingGeoLocation";
CALENDARWEATHERKIT_EXPORT NSString * const WMLocationCodingGeoLocationLat = @"WMLocationCodingGeoLocationLat";
CALENDARWEATHERKIT_EXPORT NSString * const WMLocationCodingGeoLocationLong = @"WMLocationCodingGeoLocationLong";
CALENDARWEATHERKIT_EXPORT NSString * const WMLocationCodingLocationID = @"WMLocationCodingLocationID";
CALENDARWEATHERKIT_EXPORT NSString * const WMLocationCodingState = @"WMLocationCodingState";
CALENDARWEATHERKIT_EXPORT NSString * const WMLocationCodingStateAbbreviation = @"WMLocationCodingStateAbbreviation";
CALENDARWEATHERKIT_EXPORT NSString * const WMLocationCodingTimeZone = @"WMLocationCodingTimeZone";
CALENDARWEATHERKIT_EXPORT NSString * const WMLocationCodingWoeid = @"WMLocationCodingWoeid";
CALENDARWEATHERKIT_EXPORT NSString * const WMWeatherDataCodingConditionCode = @"WMWeatherDataCodingConditionCode";
CALENDARWEATHERKIT_EXPORT NSString * const WMWeatherDataCodingConditionLocalizedString = @"@WMWeatherDataCodingConditionLocalizedString";
CALENDARWEATHERKIT_EXPORT NSString * const WMWeatherDataCodingCreationDate = @"WMWeatherDataCodingCreationDate";
CALENDARWEATHERKIT_EXPORT NSString * const WMWeatherDataCodingImageLargeURL = @"WMWeatherDataCodingImageLargeURL";
CALENDARWEATHERKIT_EXPORT NSString * const WMWeatherDataCodingImageSmallURL = @"WMWeatherDataCodingImageSmallURL";
CALENDARWEATHERKIT_EXPORT NSString * const WMWeatherDataCodingLocationLatitude = @"WMWeatherDataCodingLocationLatitude";
CALENDARWEATHERKIT_EXPORT NSString * const WMWeatherDataCodingLocationLongitude = @"WMWeatherDataCodingLocationLongitude";
CALENDARWEATHERKIT_EXPORT NSString * const WMWeatherDataCodingLocationObject = @"WMWeatherDataCodingLocationObject";
CALENDARWEATHERKIT_EXPORT NSString * const WMWeatherDataCodingNaturalLanguageStringCelsius = @"WMWeatherDataCodingNaturalLanguageStringCelsius";
CALENDARWEATHERKIT_EXPORT NSString * const WMWeatherDataCodingNaturalLanguageStringFahrenheit = @"WMWeatherDataCodingNaturalLanguageStringFahrenheit";
CALENDARWEATHERKIT_EXPORT NSString * const WMWeatherDataCodingRepresentedDate = @"WMWeatherDataCodingRepresentedDate";
CALENDARWEATHERKIT_EXPORT NSString * const WMWeatherDataCodingTemperatureCelsius = @"WMWeatherDataCodingTemperatureCelsius";
CALENDARWEATHERKIT_EXPORT NSString * const WMWeatherDataCodingTemperatureHighCelsius = @"WMWeatherDataCodingTemperatureHighCelsius";
CALENDARWEATHERKIT_EXPORT NSString * const WMWeatherDataCodingTemperatureHighColor = @"WMWeatherDataCodingTemperatureHighColor";
CALENDARWEATHERKIT_EXPORT NSString * const WMWeatherDataCodingTemperatureLowCelsius = @"WMWeatherDataCodingTemperatureLowCelsius";
CALENDARWEATHERKIT_EXPORT NSString * const WMWeatherDataCodingTemperatureLowColor = @"WMWeatherDataCodingTemperatureLowColor";
CALENDARWEATHERKIT_EXPORT NSString * const WMWeatherDataCodingWeatherDataType = @"WMWeatherDataCodingWeatherDataType";

static inline void CalendarWeatherKitForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define CALENDARWEATHERKIT_FWD_CLASS(Cls) \
	CALENDARWEATHERKIT_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { CalendarWeatherKitForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { CalendarWeatherKitForwardInvocation(self, inv); } \
	@end

CALENDARWEATHERKIT_FWD_CLASS(WMLogSubsystem)
CALENDARWEATHERKIT_FWD_CLASS(WMObject)
CALENDARWEATHERKIT_FWD_CLASS(WMTypes)
CALENDARWEATHERKIT_FWD_CLASS(WMWeatherStore)
CALENDARWEATHERKIT_FWD_CLASS(WMLocation)
CALENDARWEATHERKIT_FWD_CLASS(WMWeatherData)

#undef CALENDARWEATHERKIT_FWD_CLASS
