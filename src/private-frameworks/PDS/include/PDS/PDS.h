/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef PDS_H
#define PDS_H

#import <Foundation/Foundation.h>

#ifndef PDS_EXPORT
#define PDS_EXPORT __attribute__((visibility("default")))
#endif

extern PDS_EXPORT NSString * const PDSCDCacheErrorDomain;
extern PDS_EXPORT NSString * const PDSInternalClientIDEntitlementKey;
extern PDS_EXPORT NSString * const PDSInternalDaemonMachServiceName;
extern PDS_EXPORT NSString * const PDSInternalToolEntitlementKey;
extern PDS_EXPORT NSString * const PDSInternalWildcardClientID;
extern PDS_EXPORT NSString * const PDSRegistrarErrorDomain;
extern PDS_EXPORT NSString * const PDSUserErrorDomain;
extern PDS_EXPORT NSString * const PDSXPCErrorDomain;

/* GUESS: Darling guest probe saw NON_OBJC_OR_FAULT; value unknown, needs a C-string probe. */
extern PDS_EXPORT const char * const PDSHeartbeatMaintenanceXPCActivityIdentifier;

/* GUESS: exact C signatures and return types unknown. */
#ifdef __cplusplus
extern "C" {
#endif
extern PDS_EXPORT void *PDSStringForEntryState(void);
extern PDS_EXPORT void *pds_defaultLog(void);
extern PDS_EXPORT void *pds_oversizedLog(void);
extern PDS_EXPORT void *pds_serverBagLog(void);
#ifdef __cplusplus
}
#endif

PDS_EXPORT
@interface PDSEntry : NSObject
@end

PDS_EXPORT
@interface PDSRegistrar : NSObject
@end

PDS_EXPORT
@interface PDSRegistration : NSObject
@end

PDS_EXPORT
@interface PDSRemoteRegistry : NSObject
@end

PDS_EXPORT
@interface PDSUser : NSObject
@end

PDS_EXPORT
@interface PDSXPCAdapter : NSObject
@end

PDS_EXPORT
@interface PDSXPCConnector : NSObject
@end

PDS_EXPORT
@interface PDSXPCInterface : NSObject
@end

#endif
