/*
 * Copyright (C) 2026 Darling Developers
 *
 * This file is part of Darling.
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#ifndef FMIPCORE_SHIMS_H
#define FMIPCORE_SHIMS_H

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

@interface SPOwnerSession : NSObject
@end

@interface SPUnknownBeacon : NSObject
@end

typedef enum SPIgnoreTrackingUntil : NSInteger {
    SPIgnoreTrackingUntilEndOfDay = 0,
    SPIgnoreTrackingUntilIndefinitely = 1,
} SPIgnoreTrackingUntil;

typedef enum SPPlaySoundContext : NSInteger {
    SPPlaySoundContextDefault = 0,
    SPPlaySoundContextUnknownItem = 1,
    SPPlaySoundContextAccessory = 2,
} SPPlaySoundContext;

@interface AKAppleIDAuthenticationContext : NSObject
@end

@interface AKAppleIDAuthenticationController : NSObject
@end

@protocol AKAuthenticationUIProvider <NSObject>
@end

typedef enum UNAuthorizationStatus : NSInteger {
    UNAuthorizationStatusNotDetermined = 0,
    UNAuthorizationStatusDenied = 1,
    UNAuthorizationStatusAuthorized = 2,
    UNAuthorizationStatusProvisional = 3,
    UNAuthorizationStatusEphemeral = 4,
} UNAuthorizationStatus;

NS_ASSUME_NONNULL_END

#endif /* FMIPCORE_SHIMS_H */
