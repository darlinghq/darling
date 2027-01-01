/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef MEDIASTREAM_H
#define MEDIASTREAM_H

#import <Foundation/Foundation.h>

#ifndef MEDIASTREAM_EXPORT
#define MEDIASTREAM_EXPORT __attribute__((visibility("default")))
#endif

/* Resolved NSString constants (17 symbols). */
extern MEDIASTREAM_EXPORT NSString * const kMSASConnectionErrorDomain;
extern MEDIASTREAM_EXPORT NSString * const kMSASServiceName;
extern MEDIASTREAM_EXPORT NSString * const kMSAuthenticationManagerDidReceiveAuthenticationChangeNotification;
extern MEDIASTREAM_EXPORT NSString * const kMSBatteryPowerMonitorExternalPowerSourceChangedNotification;
extern MEDIASTREAM_EXPORT NSString * const kMSCServerSideConfigurationDidChangeNotification;
extern MEDIASTREAM_EXPORT NSString * const kMSCXPCReplyError;
extern MEDIASTREAM_EXPORT NSString * const kMSCXPCReplyRetval;
extern MEDIASTREAM_EXPORT NSString * const kMSIDSFacility;
extern MEDIASTREAM_EXPORT NSString * const kMSMMCSFacility;
extern MEDIASTREAM_EXPORT NSString * const kMSMachServiceName;
extern MEDIASTREAM_EXPORT NSString * const kMSPerfFacility;
extern MEDIASTREAM_EXPORT NSString * const kMSPhotoStreamFacility;
extern MEDIASTREAM_EXPORT NSString * const kMSPowerBudgetDidBeginAllowingFileTransferNotification;
extern MEDIASTREAM_EXPORT NSString * const kMSPowerBudgetDidEndAllowingFileTransferNotification;
extern MEDIASTREAM_EXPORT NSString * const kMSSharedStreamFacility;
extern MEDIASTREAM_EXPORT NSString * const kMSmstreamdErrorDomain;
extern MEDIASTREAM_EXPORT NSString * const kMSmstreamdFacility;

/* GUESS: unresolved constant candidates (types and values unknown; NULL stub slots). */
extern MEDIASTREAM_EXPORT const void * const kMSServerSideConfigurationDidChangeNotification;
extern MEDIASTREAM_EXPORT const void * const kXPCSequenceKey;

/* GUESS: presence-only global/function stubs (signatures and behaviors unknown). */
MEDIASTREAM_EXPORT void *MSAlbumSharingInitialize(void);
MEDIASTREAM_EXPORT void *MSMSLocalizedString(void);
MEDIASTREAM_EXPORT void *MSMediaStreamInitialize(void);
MEDIASTREAM_EXPORT void *XPCSetLogBlocks(void);
MEDIASTREAM_EXPORT void *_MSASSetDaemon(void);
MEDIASTREAM_EXPORT void *_MSSetDaemon(void);
MEDIASTREAM_EXPORT void *_XPCLog(void);
MEDIASTREAM_EXPORT void *_XPCShouldLog(void);

/* Objective-C forwarding-stub classes (21 classes, 42 symbols). */
MEDIASTREAM_EXPORT
@interface MSAMNotificationInfo : NSObject
@end

MEDIASTREAM_EXPORT
@interface MSASConnection : NSObject
@end

MEDIASTREAM_EXPORT
@interface MSASPlatformImplementation : NSObject
@end

MEDIASTREAM_EXPORT
@interface MSAlertManager : NSObject
@end

MEDIASTREAM_EXPORT
@interface MSAuthenticationManager : NSObject
@end

MEDIASTREAM_EXPORT
@interface MSBatteryPowerMonitor : NSObject
@end

MEDIASTREAM_EXPORT
@interface MSClientSidePauseContext : NSObject
@end

MEDIASTREAM_EXPORT
@interface MSConnection : NSObject
@end

MEDIASTREAM_EXPORT
@interface MSMSPlatform : NSObject
@end

MEDIASTREAM_EXPORT
@interface MSPBTimerContext : NSObject
@end

MEDIASTREAM_EXPORT
@interface MSPauseManager : NSObject
@end

MEDIASTREAM_EXPORT
@interface MSPowerAssertionManager : NSObject
@end

MEDIASTREAM_EXPORT
@interface MSPowerBudget : NSObject
@end

MEDIASTREAM_EXPORT
@interface XPCClientConnection : NSObject
@end

MEDIASTREAM_EXPORT
@interface XPCNSClientConnection : NSObject
@end

MEDIASTREAM_EXPORT
@interface XPCNSRequest : NSObject
@end

MEDIASTREAM_EXPORT
@interface XPCNSServiceConnection : NSObject
@end

MEDIASTREAM_EXPORT
@interface XPCNSServiceListener : NSObject
@end

MEDIASTREAM_EXPORT
@interface XPCRequest : NSObject
@end

MEDIASTREAM_EXPORT
@interface XPCServiceConnection : NSObject
@end

MEDIASTREAM_EXPORT
@interface XPCServiceListener : NSObject
@end

#endif
