/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef EXCHANGESYNCEXPRESS_H
#define EXCHANGESYNCEXPRESS_H

#import <Foundation/Foundation.h>

FOUNDATION_EXPORT NSString *const ESDCalendarDirectorySearchRecordType_Groups;
FOUNDATION_EXPORT NSString *const ESDCalendarDirectorySearchRecordType_Locations;
FOUNDATION_EXPORT NSString *const ESDCalendarDirectorySearchRecordType_Resources;
FOUNDATION_EXPORT NSString *const ESDCalendarDirectorySearchRecordType_Users;
FOUNDATION_EXPORT NSString *const ESErrorDomain;
FOUNDATION_EXPORT NSString *const kESDPortName;
FOUNDATION_EXPORT NSString *const kESExchangeAccountWipeOnly;
FOUNDATION_EXPORT NSString *const kESExchangeDeviceID;
FOUNDATION_EXPORT NSString *const kESExchangeUserEnrollmentMode;
FOUNDATION_EXPORT NSString *const kESMailChangeNotification;

FOUNDATION_EXPORT const char *const ExchangeSyncDaemonShutdownRequestNoteName;
FOUNDATION_EXPORT double ExchangeSyncExpressVersionNumber;
FOUNDATION_EXPORT const unsigned char ExchangeSyncExpressVersionString[];

FOUNDATION_EXPORT void *ESECalendarAvailabilityTypeAsString(void);

@interface ESDAMContainerIDCacheKey : NSObject
@end
@interface ESDConnection : NSObject
@end
@interface ESDownloadContext : NSObject
@end
@interface ESECalendarAvailabilityContext : NSObject
@end
@interface ESECalendarAvailabilitySpan : NSObject
@end
@interface ESECalendarDirectorySearchContext : NSObject
@end
@interface ESECalendarDirectorySearchResult : NSObject
@end
@interface ESEGrantedDelegate : NSObject
@end
@interface ESEGrantedDelegateContext : NSObject
@end
@interface ESEGrantedDelegatesListContext : NSObject
@end
@interface ESSharedCalendarContext : NSObject
@end

#endif
