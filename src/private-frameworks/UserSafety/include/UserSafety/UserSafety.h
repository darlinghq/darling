/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef USERSAFETY_H
#define USERSAFETY_H

#import <Foundation/Foundation.h>

#ifndef USERSAFETY_EXPORT
#define USERSAFETY_EXPORT __attribute__((visibility("default")))
#endif

extern USERSAFETY_EXPORT NSString * const USErrorDomain;
extern USERSAFETY_EXPORT NSString * const kUserSafetyServiceEntitlement;

/* GUESS: observed as TAGGED_OR_NON_OBJC (not NSString) in Rung 4 probe; placeholder only. */
extern USERSAFETY_EXPORT const void * const kUSLogSubsystem;

/* GUESS: presence-only in Rung 4 probe; types/values follow standard framework version convention. */
extern USERSAFETY_EXPORT double UserSafetyVersionNumber;
extern USERSAFETY_EXPORT const unsigned char UserSafetyVersionString[];

/* GUESS: presence-only in Rung 4 probe; true kinds, signatures, and behavior unknown. */
USERSAFETY_EXPORT void *USError(void);
USERSAFETY_EXPORT void *USErrorCausedBy(void);

USERSAFETY_EXPORT
@interface USAnalysisEnablementSubscription : NSObject
@end

USERSAFETY_EXPORT
@interface USEntitlements : NSObject
@end

USERSAFETY_EXPORT
@interface USLog : NSObject
@end

USERSAFETY_EXPORT
@interface USManagedSettingsReader : NSObject
@end

USERSAFETY_EXPORT
@interface USSensitivityAnalyzer : NSObject
@end

#endif
