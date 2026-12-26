/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef HERODATACLIENT_H
#define HERODATACLIENT_H

#import <Foundation/Foundation.h>
#import <ProtocolBuffer/PBCodable.h>

#ifndef HERODATACLIENT_EXPORT
#define HERODATACLIENT_EXPORT __attribute__((visibility("default")))
#endif

/* GUESS: exact C/ObjC declared type unknown (NSString *const vs CFStringRef). */
extern HERODATACLIENT_EXPORT NSString *const kATXHeroAppDecodeErrorDomain;
extern HERODATACLIENT_EXPORT NSString *const kATXHeroAppUninstalledOrUnknownBundleId;
extern HERODATACLIENT_EXPORT NSString *const kATXHeroDataXPCInterfaceMachServiceName;

/* GUESS: exact C types, bit widths, and macOS numeric values unknown; zero-initialized placeholders. */
extern HERODATACLIENT_EXPORT const int kATXHeroAppDecodeErrorCode;
extern HERODATACLIENT_EXPORT const int kATXHeroAppDefaultIsTouristApp;
extern HERODATACLIENT_EXPORT const int kATXHeroAppDefaultLatitudeAndLongitude;
extern HERODATACLIENT_EXPORT const int kATXHeroAppDefaultRadius;
extern HERODATACLIENT_EXPORT const int kATXHeroAppDefaultRank;
extern HERODATACLIENT_EXPORT const int kATXHeroAppScoreNotSet;
extern HERODATACLIENT_EXPORT const int kATXHeroAppUninstalledOrUnknownAdamId;

/* GUESS: exact signatures, parameter types, return types, and behavior unknown. */
extern HERODATACLIENT_EXPORT void *ATXHeroDataXPCInterface(void);
extern HERODATACLIENT_EXPORT void *ATXPBHeroAppPredictionReadFrom(void);

/* GUESS: exact version symbol values were not probed. */
extern HERODATACLIENT_EXPORT const double HeroDataClientVersionNumber;
extern HERODATACLIENT_EXPORT const unsigned char HeroDataClientVersionString[];

/* No exported ivars in upstream export metadata; do not fabricate padding ivars. */
HERODATACLIENT_EXPORT
@interface ATXHeroData : NSObject
@end

HERODATACLIENT_EXPORT
@interface ATXHeroDataClient : NSObject
@end

HERODATACLIENT_EXPORT
@interface ATXPBHeroAppPrediction : PBCodable {
@protected
	/* GUESS: ivar types, declaration order, sizes, and byte offsets unknown. */
	id _adamId;
	id _bundleId;
	id _clipMetadata;
	id _has;
	id _isTouristApp;
	id _latitude;
	id _latitudeAtPredictionTime;
	id _longitude;
	id _longitudeAtPredictionTime;
	id _poiCategory;
	id _poiMuid;
	id _radius;
	id _rank;
	id _score;
	id _urlHash;
}
@end

#endif
