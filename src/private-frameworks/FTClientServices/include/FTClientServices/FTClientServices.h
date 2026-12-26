/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef FTCLIENTSERVICES_H
#define FTCLIENTSERVICES_H

#import <Foundation/Foundation.h>

#ifndef FTCLIENTSERVICES_EXPORT
#define FTCLIENTSERVICES_EXPORT __attribute__((visibility("default")))
#endif

extern FTCLIENTSERVICES_EXPORT NSString * const FTCServiceAvailabilityAvailabilityKey;
extern FTCLIENTSERVICES_EXPORT NSString * const FTCServiceAvailabilityDidChangeNotification;
extern FTCLIENTSERVICES_EXPORT NSString * const FTCServiceAvailabilityServiceTypeKey;
extern FTCLIENTSERVICES_EXPORT NSString * const FTCServiceNameCalling;
extern FTCLIENTSERVICES_EXPORT NSString * const FTCServiceNameFaceTime;
extern FTCLIENTSERVICES_EXPORT NSString * const FTCServiceNameMadrid;
extern FTCLIENTSERVICES_EXPORT NSString * const FTCServiceNameiMessage;

/* GUESS: presence-only in Rung 4 probe; true kinds, signatures, and behavior unknown. */
FTCLIENTSERVICES_EXPORT void *FTCServiceNameForServiceType(void);
FTCLIENTSERVICES_EXPORT void *FTCServiceTypeForServiceName(void);

FTCLIENTSERVICES_EXPORT
@interface FTCServiceAvailabilityCenter : NSObject
@end

#endif
