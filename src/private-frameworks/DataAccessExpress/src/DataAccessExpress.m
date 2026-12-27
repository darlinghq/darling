/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <DataAccessExpress/DataAccessExpress.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "DataAccessExpress.m must be compiled with MRC (-fno-objc-arc)"
#endif

DATAACCESSEXPRESS_EXPORT NSString * const ASClientAccountDumpStatusNotification = @"ASClientAccountDumpStatusNotification";
DATAACCESSEXPRESS_EXPORT NSString * const ASPolicyErrorCodeKey = @"ASPolicyErrorCodeKey";
DATAACCESSEXPRESS_EXPORT NSString * const ASPolicyErrorKey = @"ASPolicyErrorKey";
DATAACCESSEXPRESS_EXPORT NSString * const ASPolicyKey = @"ASPolicyKey";
DATAACCESSEXPRESS_EXPORT NSString * const ASPolicyKeyChangedNotification = @"ASPolicyKeyChangedNotification";
DATAACCESSEXPRESS_EXPORT NSString * const BehaviorOptionsAppID = @"com.apple.DataAccess.BehaviorOptions";
DATAACCESSEXPRESS_EXPORT NSString * const BehaviorOptionsKey = @"BehaviorOptions";
DATAACCESSEXPRESS_EXPORT NSString * const DAAccountConfigChanged = @"DAAccountConfigChanged";
DATAACCESSEXPRESS_EXPORT NSString * const DAChangedAccountID = @"DAChangedAccountID";
DATAACCESSEXPRESS_EXPORT NSString * const DAChangedFolderIDs = @"DAChangedFolders";
DATAACCESSEXPRESS_EXPORT NSString * const DADCalendarDirectorySearchRecordType_Groups = @"Groups";
DATAACCESSEXPRESS_EXPORT NSString * const DADCalendarDirectorySearchRecordType_Locations = @"Locations";
DATAACCESSEXPRESS_EXPORT NSString * const DADCalendarDirectorySearchRecordType_Resources = @"Resources";
DATAACCESSEXPRESS_EXPORT NSString * const DADCalendarDirectorySearchRecordType_Users = @"Users";
DATAACCESSEXPRESS_EXPORT NSString * const DAErrorDomain = @"DAErrorDomain";
DATAACCESSEXPRESS_EXPORT NSString * const DAPubCalErrorDomain = @"DAPubCalErrorDomain";
DATAACCESSEXPRESS_EXPORT NSString * const DAUnderlyingStatusCodeKey = @"DAUnderlyingStatusCodeKey";
DATAACCESSEXPRESS_EXPORT NSString * const DataAccessMonitoredFolderUpdated = @"DataAccessMonitoredFolderUpdated";
DATAACCESSEXPRESS_EXPORT NSString * const DataAccessMonitoringConnectionFailed = @"DataAccessMonitoringConnectionFailed";
DATAACCESSEXPRESS_EXPORT NSString * const kContactSearchBase = @"ContactSearchBase";
DATAACCESSEXPRESS_EXPORT NSString * const kContactSearchIncludePhotos = @"ContactSearchIncludePhotos";
DATAACCESSEXPRESS_EXPORT NSString * const kContactSearchScope = @"ContactSearchScope";
DATAACCESSEXPRESS_EXPORT NSString * const kDACPLoggingCustomConsoleLevelDefaultsDomainKey = @"consoleLevelDefaultsDomain";
DATAACCESSEXPRESS_EXPORT NSString * const kDACPLoggingCustomConsoleLevelDefaultsKeyKey = @"consoleLevelDefaultsKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDACPLoggingCustomConsoleUsesRealLevelsKey = @"consoleUsesRealLevels";
DATAACCESSEXPRESS_EXPORT NSString * const kDACPLoggingCustomCreateConsoleLogFormatBlock = @"createConsoleLogFormatBlock";
DATAACCESSEXPRESS_EXPORT NSString * const kDACPLoggingCustomCreateFileLogFormatBlock = @"createFileLogFormatBlock";
DATAACCESSEXPRESS_EXPORT NSString * const kDACPLoggingCustomCreateLogFormatBlock = @"createLogFormatBlock";
DATAACCESSEXPRESS_EXPORT NSString * const kDACPLoggingCustomDidCreateNewFileBlock = @"didCreateNewFileBlock";
DATAACCESSEXPRESS_EXPORT NSString * const kDACPLoggingCustomLogDirectoryKey = @"logDirectory";
DATAACCESSEXPRESS_EXPORT NSString * const kDACPLoggingCustomLogFileLevelDefaultsDomainKey = @"logFileLevelDefaultsDomain";
DATAACCESSEXPRESS_EXPORT NSString * const kDACPLoggingCustomLogFileLevelDefaultsKeyKey = @"logFileLevelDefaultsKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDACPLoggingCustomLogNameKey = @"logName";
DATAACCESSEXPRESS_EXPORT NSString * const kDACPLoggingCustomMaxConsoleLevelKey = @"maxConsoleLevel";
DATAACCESSEXPRESS_EXPORT NSString * const kDACPLoggingCustomMaxLogFileCountKey = @"maxLogFileCount";
DATAACCESSEXPRESS_EXPORT NSString * const kDACPLoggingCustomMaxLogFileLevelKey = @"maxLogFileLevel";
DATAACCESSEXPRESS_EXPORT NSString * const kDACPLoggingCustomMaxLogFileSizeKey = @"maxLogFileSize";
DATAACCESSEXPRESS_EXPORT NSString * const kDACPLoggingCustomWantsCompressedFilesKey = @"wantsCompressedFiles";
DATAACCESSEXPRESS_EXPORT NSString * const kDACPLoggingCustomWillLogToConsoleBlock = @"willLogToConsoleBlock";
DATAACCESSEXPRESS_EXPORT NSString * const kDACPLoggingCustomWillLogToLogFileBlock = @"willLogToFileBlock";
DATAACCESSEXPRESS_EXPORT NSString * const kDACPLoggingEnableNewlinesKey = @"enableNewlines";
DATAACCESSEXPRESS_EXPORT NSString * const kDADPortName = @"com.apple.dataaccess.dataaccessd";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEAccountIDKey = @"kDAEAccountIdKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEAccountOwnerAddressesKey = @"kDAEAccountOwnerAddressesKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEAccountOwnerPreferredAddressKey = @"kDAEAccountOwnerPreferredAddressKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEAccountServerHostKey = @"kDAEAccountServerHostKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEAccountServerPortKey = @"kDAEAccountServerPortKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEAccountServerUseSSLKey = @"kDAEAccountServerUseSSLKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEActiveSyncDeviceIdentifierKey = @"kDAEActiveSyncDeviceIdentifierKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEAddressesKey = @"kDAEAddressesKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEAgentMonitoringNeedsReply = @"kDAEAgentMonitoringNeedsReply";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEAgentMonitoringToken = @"kDAEAgentMonitoringToken";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEAsyncProcessMeetingRequests = @"kDAEAsyncProcessMeetingRequests";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEAttachmentDownloadFinished = @"kDAEAttachmentDownloadFinished";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEAttachmentDownloadIdKey = @"kDAEAttachmentDownloadIdKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEAttachmentDownloadProgress = @"kDAEAttachmentDownloadProgress";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEAttachmentIdsKey = @"kDAEAttachmentIdsKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEAttachmentUUIDKey = @"kDAEAttachmentUUIDKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEBeginDownloadingAttachment = @"kDAEBeginDownloadingAttachment";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEBeginMonitoringFolders = @"kDAEBeginMonitoringFolders";

static inline void DataAccessExpressForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define DATAACCESSEXPRESS_FWD_CLASS(Cls) \
	DATAACCESSEXPRESS_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { DataAccessExpressForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { DataAccessExpressForwardInvocation(self, inv); } \
	@end

DATAACCESSEXPRESS_FWD_CLASS(CalDAVOfficeHour)
DATAACCESSEXPRESS_FWD_CLASS(DAAccountChangeInfo)
DATAACCESSEXPRESS_FWD_CLASS(DAAccountExternalIdentificationInfo)
DATAACCESSEXPRESS_FWD_CLASS(DABehaviorOptions)
DATAACCESSEXPRESS_FWD_CLASS(DACPLogDFile)
DATAACCESSEXPRESS_FWD_CLASS(DACPLogShared)
DATAACCESSEXPRESS_FWD_CLASS(DACheckSubscribedCalendarIsJunkContext)
DATAACCESSEXPRESS_FWD_CLASS(DAContactSearchResultElement)
DATAACCESSEXPRESS_FWD_CLASS(DADAMContainerIDCacheKey)
DATAACCESSEXPRESS_FWD_CLASS(DADConnection)
DATAACCESSEXPRESS_FWD_CLASS(DADisableableObject)
DATAACCESSEXPRESS_FWD_CLASS(DADownloadContext)
DATAACCESSEXPRESS_FWD_CLASS(DAECalendarAvailabilityContext)
DATAACCESSEXPRESS_FWD_CLASS(DAECalendarAvailabilitySpan)
DATAACCESSEXPRESS_FWD_CLASS(DAECalendarDirectorySearchContext)
DATAACCESSEXPRESS_FWD_CLASS(DAECalendarDirectorySearchResult)
DATAACCESSEXPRESS_FWD_CLASS(DAEGrantedDelegate)
DATAACCESSEXPRESS_FWD_CLASS(DAEGrantedDelegatesListContext)
DATAACCESSEXPRESS_FWD_CLASS(DAEGroupExpansionContext)
DATAACCESSEXPRESS_FWD_CLASS(DAEHolidayCalendarFetchResult)
DATAACCESSEXPRESS_FWD_CLASS(DAEPublishedCalendarContext)
DATAACCESSEXPRESS_FWD_CLASS(DAESubscribedCalendarSummary)
DATAACCESSEXPRESS_FWD_CLASS(DAESubscriptionCalendarDownloadContext)
DATAACCESSEXPRESS_FWD_CLASS(DAEUpdateGrantedDelegatePermissionContext)
DATAACCESSEXPRESS_FWD_CLASS(DAFolderChange)
DATAACCESSEXPRESS_FWD_CLASS(DAHolidayCalendarsFetchContext)
DATAACCESSEXPRESS_FWD_CLASS(DAOfficeHoursContext)
DATAACCESSEXPRESS_FWD_CLASS(DAOofParams)
DATAACCESSEXPRESS_FWD_CLASS(DASearchQuery)
DATAACCESSEXPRESS_FWD_CLASS(DASharedAccountProperties)
DATAACCESSEXPRESS_FWD_CLASS(DASharedCalendarContext)
DATAACCESSEXPRESS_FWD_CLASS(DAStatusReport)
DATAACCESSEXPRESS_FWD_CLASS(DATrafficLogFilename)
DATAACCESSEXPRESS_FWD_CLASS(DAContactsSearchQuery)
DATAACCESSEXPRESS_FWD_CLASS(DAMailboxSearchQuery)
DATAACCESSEXPRESS_FWD_CLASS(DAOofSettingsInfo)

#undef DATAACCESSEXPRESS_FWD_CLASS
