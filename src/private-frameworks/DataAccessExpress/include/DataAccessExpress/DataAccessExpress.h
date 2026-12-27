/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef DATAACCESSEXPRESS_H
#define DATAACCESSEXPRESS_H

#import <Foundation/Foundation.h>

#ifndef DATAACCESSEXPRESS_EXPORT
#define DATAACCESSEXPRESS_EXPORT __attribute__((visibility("default")))
#endif

DATAACCESSEXPRESS_EXPORT extern NSString * const ASClientAccountDumpStatusNotification;
DATAACCESSEXPRESS_EXPORT extern NSString * const ASPolicyErrorCodeKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const ASPolicyErrorKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const ASPolicyKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const ASPolicyKeyChangedNotification;
DATAACCESSEXPRESS_EXPORT extern NSString * const BehaviorOptionsAppID;
DATAACCESSEXPRESS_EXPORT extern NSString * const BehaviorOptionsKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const DAAccountConfigChanged;
DATAACCESSEXPRESS_EXPORT extern NSString * const DAChangedAccountID;
DATAACCESSEXPRESS_EXPORT extern NSString * const DAChangedFolderIDs;
DATAACCESSEXPRESS_EXPORT extern NSString * const DADCalendarDirectorySearchRecordType_Groups;
DATAACCESSEXPRESS_EXPORT extern NSString * const DADCalendarDirectorySearchRecordType_Locations;
DATAACCESSEXPRESS_EXPORT extern NSString * const DADCalendarDirectorySearchRecordType_Resources;
DATAACCESSEXPRESS_EXPORT extern NSString * const DADCalendarDirectorySearchRecordType_Users;
DATAACCESSEXPRESS_EXPORT extern NSString * const DAErrorDomain;
DATAACCESSEXPRESS_EXPORT extern NSString * const DAPubCalErrorDomain;
DATAACCESSEXPRESS_EXPORT extern NSString * const DAUnderlyingStatusCodeKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const DataAccessMonitoredFolderUpdated;
DATAACCESSEXPRESS_EXPORT extern NSString * const DataAccessMonitoringConnectionFailed;
DATAACCESSEXPRESS_EXPORT extern NSString * const kContactSearchBase;
DATAACCESSEXPRESS_EXPORT extern NSString * const kContactSearchIncludePhotos;
DATAACCESSEXPRESS_EXPORT extern NSString * const kContactSearchScope;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDACPLoggingCustomConsoleLevelDefaultsDomainKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDACPLoggingCustomConsoleLevelDefaultsKeyKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDACPLoggingCustomConsoleUsesRealLevelsKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDACPLoggingCustomCreateConsoleLogFormatBlock;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDACPLoggingCustomCreateFileLogFormatBlock;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDACPLoggingCustomCreateLogFormatBlock;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDACPLoggingCustomDidCreateNewFileBlock;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDACPLoggingCustomLogDirectoryKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDACPLoggingCustomLogFileLevelDefaultsDomainKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDACPLoggingCustomLogFileLevelDefaultsKeyKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDACPLoggingCustomLogNameKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDACPLoggingCustomMaxConsoleLevelKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDACPLoggingCustomMaxLogFileCountKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDACPLoggingCustomMaxLogFileLevelKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDACPLoggingCustomMaxLogFileSizeKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDACPLoggingCustomWantsCompressedFilesKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDACPLoggingCustomWillLogToConsoleBlock;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDACPLoggingCustomWillLogToLogFileBlock;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDACPLoggingEnableNewlinesKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDADPortName;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEAccountIDKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEAccountOwnerAddressesKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEAccountOwnerPreferredAddressKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEAccountServerHostKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEAccountServerPortKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEAccountServerUseSSLKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEActiveSyncDeviceIdentifierKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEAddressesKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEAgentMonitoringNeedsReply;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEAgentMonitoringToken;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEAsyncProcessMeetingRequests;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEAttachmentDownloadFinished;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEAttachmentDownloadIdKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEAttachmentDownloadProgress;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEAttachmentIdsKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEAttachmentUUIDKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEBeginDownloadingAttachment;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEBeginMonitoringFolders;

DATAACCESSEXPRESS_EXPORT @interface CalDAVOfficeHour : NSObject @end
DATAACCESSEXPRESS_EXPORT @interface DAAccountChangeInfo : NSObject @end
DATAACCESSEXPRESS_EXPORT @interface DAAccountExternalIdentificationInfo : NSObject @end
DATAACCESSEXPRESS_EXPORT @interface DABehaviorOptions : NSObject @end
DATAACCESSEXPRESS_EXPORT @interface DACPLogDFile : NSObject @end
DATAACCESSEXPRESS_EXPORT @interface DACPLogShared : NSObject @end
DATAACCESSEXPRESS_EXPORT @interface DACheckSubscribedCalendarIsJunkContext : NSObject @end
DATAACCESSEXPRESS_EXPORT @interface DAContactSearchResultElement : NSObject @end
DATAACCESSEXPRESS_EXPORT @interface DADAMContainerIDCacheKey : NSObject @end
DATAACCESSEXPRESS_EXPORT @interface DADConnection : NSObject @end
DATAACCESSEXPRESS_EXPORT @interface DADisableableObject : NSObject @end
DATAACCESSEXPRESS_EXPORT @interface DADownloadContext : NSObject @end
DATAACCESSEXPRESS_EXPORT @interface DAECalendarAvailabilityContext : NSObject @end
DATAACCESSEXPRESS_EXPORT @interface DAECalendarAvailabilitySpan : NSObject @end
DATAACCESSEXPRESS_EXPORT @interface DAECalendarDirectorySearchContext : NSObject @end
DATAACCESSEXPRESS_EXPORT @interface DAECalendarDirectorySearchResult : NSObject @end
DATAACCESSEXPRESS_EXPORT @interface DAEGrantedDelegate : NSObject @end
DATAACCESSEXPRESS_EXPORT @interface DAEGrantedDelegatesListContext : NSObject @end
DATAACCESSEXPRESS_EXPORT @interface DAEGroupExpansionContext : NSObject @end
DATAACCESSEXPRESS_EXPORT @interface DAEHolidayCalendarFetchResult : NSObject @end
DATAACCESSEXPRESS_EXPORT @interface DAEPublishedCalendarContext : NSObject @end
DATAACCESSEXPRESS_EXPORT @interface DAESubscribedCalendarSummary : NSObject @end
DATAACCESSEXPRESS_EXPORT @interface DAESubscriptionCalendarDownloadContext : NSObject @end
DATAACCESSEXPRESS_EXPORT @interface DAEUpdateGrantedDelegatePermissionContext : NSObject @end
DATAACCESSEXPRESS_EXPORT @interface DAFolderChange : NSObject @end
DATAACCESSEXPRESS_EXPORT @interface DAHolidayCalendarsFetchContext : NSObject @end
DATAACCESSEXPRESS_EXPORT @interface DAOfficeHoursContext : NSObject @end
DATAACCESSEXPRESS_EXPORT @interface DAOofParams : NSObject @end
DATAACCESSEXPRESS_EXPORT @interface DASearchQuery : NSObject @end
DATAACCESSEXPRESS_EXPORT @interface DASharedAccountProperties : NSObject @end
DATAACCESSEXPRESS_EXPORT @interface DASharedCalendarContext : NSObject @end
DATAACCESSEXPRESS_EXPORT @interface DAStatusReport : NSObject @end
DATAACCESSEXPRESS_EXPORT @interface DATrafficLogFilename : NSObject @end
DATAACCESSEXPRESS_EXPORT @interface DAContactsSearchQuery : DASearchQuery @end
DATAACCESSEXPRESS_EXPORT @interface DAMailboxSearchQuery : DASearchQuery @end
DATAACCESSEXPRESS_EXPORT @interface DAOofSettingsInfo : DAOofParams @end

#endif
