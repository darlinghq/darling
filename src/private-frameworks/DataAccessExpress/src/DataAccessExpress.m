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
DATAACCESSEXPRESS_EXPORT NSString * const kDAECalendarAvailabilityRequestFinished = @"kDAECalendarAvailabilityRequestFinished";
DATAACCESSEXPRESS_EXPORT NSString * const kDAECalendarAvailabilityRequestIDKey = @"kDAECalendarAvailabilityRequestIDKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAECalendarAvailabilityRequestReturnedResults = @"kDAECalendarAvailabilityRequestReturnedResults";
DATAACCESSEXPRESS_EXPORT NSString * const kDAECalendarAvailabilityResultsKey = @"kDAECalendarAvailabilityResultsKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAECalendarDirectorySearchExceededResultLimitKey = @"kDAECalendarDirectorySearchExceededResultLimitKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAECalendarDirectorySearchFinished = @"kDAECalendarDirectorySearchFinished";
DATAACCESSEXPRESS_EXPORT NSString * const kDAECalendarDirectorySearchIDKey = @"kDAECalendarDirectorySearchIDKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAECalendarDirectorySearchRecordTypesKey = @"kDAECalendarDirectorySearchRecordTypesKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAECalendarDirectorySearchResultLimitKey = @"kDAECalendarDirectorySearchResultLimitKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAECalendarDirectorySearchResultsKey = @"kDAECalendarDirectorySearchResultsKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAECalendarDirectorySearchReturnedResults = @"kDAECalendarDirectorySearchReturnedResults";
DATAACCESSEXPRESS_EXPORT NSString * const kDAECalendarDirectorySearchTermsKey = @"kDAECalendarDirectorySearchTermsKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAECalendarShareResponseFinished = @"kDAECalendarShareResponseFinished";
DATAACCESSEXPRESS_EXPORT NSString * const kDAECancelCalendarAvailabilityRequest = @"kDAECancelCalendarAvailabilityRequest";
DATAACCESSEXPRESS_EXPORT NSString * const kDAECancelCalendarDirectorySearch = @"kDAECancelCalendarDirectorySearch";
DATAACCESSEXPRESS_EXPORT NSString * const kDAECancelDownloadSubscribedCalendar = @"kDAECancelDownloadSubscribedCalendar";
DATAACCESSEXPRESS_EXPORT NSString * const kDAECancelDownloadingAttachment = @"kDAECancelDownloadingAttachment";
DATAACCESSEXPRESS_EXPORT NSString * const kDAECancelGrantedDelegatesListRequest = @"kDAECancelGrantedDelegatesListRequest";
DATAACCESSEXPRESS_EXPORT NSString * const kDAECancelPublish = @"kDAECancelPublish";
DATAACCESSEXPRESS_EXPORT NSString * const kDAECancelServerContactsSearch = @"kDAECancelServerContactsSearch";
DATAACCESSEXPRESS_EXPORT NSString * const kDAECheckSubscribedCalendarIsJunk = @"kDAECheckSubscribedCalendarIsJunk";
DATAACCESSEXPRESS_EXPORT NSString * const kDAECheckSubscribedCalendarIsJunkFinished = @"kDAECheckSubscribedCalendarIsJunkFinished";
DATAACCESSEXPRESS_EXPORT NSString * const kDAECheckSubscribedCalendarIsJunkIdKey = @"kDAECheckSubscribedCalendarIsJunkIdKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAECheckSubscribedCalendarJunkStatusKey = @"kDAECheckSubscribedCalendarJunkStatusKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEContinueMovePublishedCalendar = @"kDAEContinueMovePublishedCalendar";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEDataclassesBitmaskKey = @"kDAEDataclassesBitmaskKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEDownloadSubscribedCalendar = @"kDAEDownloadSubscribedCalendar";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEDownloadSubscribedCalendarFinished = @"kDAEDownloadSubscribedCalendarFinished";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEDownloadSubscribedCalendarPasswordRequired = @"kDAEDownloadSubscribedCalendarPasswordRequired";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEDownloadSubscribedCalendarProgress = @"kDAEDownloadSubscribedCalendarProgress";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEDownloadedBytesKey = @"kDAEDownloadedBytesKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEEndDateKey = @"kDAEEndDateKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEErrorDataKey = @"kDAEErrorDataKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEFetchHolidayCalendars = @"kDAEFetchHolidayCalendars";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEFetchHolidayCalendarsFinished = @"kDAEFetchHolidayCalendarsFinished";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEFetchHolidayCalendarsIdKey = @"kDAEFetchHolidayCalendarsIdKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEFetchHolidayCalendarsResultsKey = @"kDAEFetchHolidayCalendarsResultsKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEFetchHolidayCalendarsResults_FetchResultsKey = @"kDAEFetchHolidayCalendarsResults_FetchResultsKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEFetchHolidayCalendarsRetryThrottleTime = @"kDAEFetchHolidayCalendarsRetryThrottleTime";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEFetchHolidayCalendarsReturnedResults = @"kDAEFetchHolidayCalendarsReturnedResults";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEFetchOfficeHours = @"kDAEFetchOfficeHours";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEFillOutEASTimeZoneInfo = @"kDAEFillOutEASTimeZoneInfo";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEFolderChangeDataKey = @"kDAEFolderChangeDataKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEFolderChangeFinished = @"kDAEFolderChangeFinished";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEFolderIDKey = @"kDAEFolderIDKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEFolderIDsKey = @"kDAEFolderIDsKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEFolderNameKey = @"kDAEFolderNameKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEFolderSyncItemsCountKey = @"kDAEFolderSyncItemsCountKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEFoldersUpdated = @"kDAEFoldersUpdated";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEGetActiveSyncDeviceIdentifier = @"kDAEGetActiveSyncDeviceIdentifier";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEGetCurrentPolicyKey = @"kDAEGetCurrentPolicyKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEGetStatusReports = @"kDAEGetStatusReports";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEGetStatusReportsFromClient = @"kDAEGetStatusReportsFromClient";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEGrantedDelegateKey = @"kDAEGrantedDelegateKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEGrantedDelegatesListRequestFinished = @"kDAEGrantedDelegatesListRequestFinished";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEGrantedDelegatesListRequestIDKey = @"kDAEGrantedDelegatesListRequestIDKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEGrantedDelegatesListResultsKey = @"kDAEGrantedDelegatesListResultsKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEGroupExpansionFinished = @"kDAEGroupExpansionFinished";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEGroupExpansionIDKey = @"kDAEGroupExpansionIDKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEGroupExpansionPrincipalPathKey = @"kDAEGroupExpansionPrincipalPathKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEHandleAccountChange = @"kDAEHandleAccountChange";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEHandleAccountChangeDataKey = @"kDAEHandleAccountChangeDataKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEHandleURL = @"kDAEHandleURL";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEIgnoredEventIDKey = @"kDAEIgnoredEventIDKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEInvalidAccountIDKey = @"kDAEInvalidAccountIDKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEIsOofSettingsSupported = @"kDAEIsOofSettingsSupported";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEIsOofSupportedKey = @"kDAEIsOofSupportedKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEIsUserRequestedKey = @"kDAEIsUserRequestedKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAELogDataAccessStatus = @"kDAELogDataAccessStatus";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEManageCalDAVServerSimulator = @"kDAEManageCalDAVServerSimulator";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEMeetingRequestDatasKey = @"kDAEMeetingRequestDatasKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEMeetingRequestIdsToClearKey = @"kDAEMeetingRequestIdsToClearKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEMeetingRequestIdsToSoftClearKey = @"kDAEMeetingRequestIdsToSoftClearKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEMessageNameKey = @"kDAEMessageNameKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEMonitoredFolderIdsAddedKey = @"kDAEMonitoredFolderIdsAddedKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEMonitoredFolderIdsDeletedKey = @"kDAEMonitoredFolderIdsDeletedKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEMonitoredFolderIdsTagKey = @"kDAEMonitoredFolderIdsTagKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEMovePublishedCalendar = @"kDAEMovePublishedCalendar";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEMovePublishedCalendarUnpublishFailed = @"kDAEMovePublishedCalendarUnpublishFailed";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEOfficeHoursDataKey = @"kDAEOfficeHoursDataKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEOfficeHoursRequestFinished = @"kDAEOfficeHoursRequestFinished";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEOfficeHoursRequestIdKey = @"kDAEOfficeHoursRequestIdKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEOofIsUpdateKey = @"kDAEOofIsUpdateKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEOofRequestIDKey = @"kDAEOofRequestIDKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEOofSettings = @"kDAEOofSettings";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEOofSettingsFinished = @"kDAEOofSettingsFinished";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEOofSettingsRequestKey = @"kDAEOofSettingsRequestKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEOofSettingsResultKey = @"kDAEOofSettingsResultKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEOpenServerContactsSearch = @"kDAEOpenServerContactsSearch";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEPerformCalendarDirectorySearch = @"kDAEPerformCalendarDirectorySearch";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEPerformGroupExpansion = @"kDAEPerformGroupExpansion";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEPersistentMonitoringKey = @"kDAEPersistentMonitoringKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEPolicyErrorCodeKey = @"kDAEPolicyErrorCodeKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEPolicyKeyChanged = @"kDAEPolicyKeyChanged";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEPolicyKeyKey = @"kDAEPolicyKeyKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEProcessFolderChange = @"kDAEProcessFolderChange";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEProcessMeetingRequests = @"kDAEProcessMeetingRequests";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEPubCalBaseURLKey = @"kDAEPubCalBaseURLKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEPubCalCalendarNameKey = @"kDAEPubCalCalendarNameKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEPubCalCalendarUUIDKey = @"kDAEPubCalCalendarUUIDKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEPubCalOldPublishedURLKey = @"kDAEPubCalOldPublishedURLKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEPubCalOptionsKey = @"kDAEPubCalOptionsKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEPubCalPasswordKey = @"kDAEPubCalPasswordKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEPubCalPublishedURLKey = @"kDAEPubCalPublishedURLKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEPubCalRequestIDKey = @"kDAEPubCalRequestIDKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEPubCalShouldContinueKey = @"kDAEPubCalShouldContinueKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEPubCalUsernameKey = @"kDAEPubCalUsernameKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEPublishCalendar = @"kDAEPublishCalendar";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEPublishFinished = @"kDAEPublishFinished";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEPublishProgressed = @"kDAEPublishProgressed";
DATAACCESSEXPRESS_EXPORT NSString * const kDAERegisterForInterrogation = @"kDAERegisterForInterrogation";
DATAACCESSEXPRESS_EXPORT NSString * const kDAERemoveStoresForAccountWithID = @"kDAERemoveStoresForAccountWithID";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEReportFolderItemsSyncResult = @"kDAEReportFolderItemsSyncResult";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEReportSharedCalendarAsJunk = @"kDAEReportSharedCalendarAsJunk";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEReportSubscribedCalendarAsJunk = @"kDAEReportSubscribedCalendarAsJunk";
DATAACCESSEXPRESS_EXPORT NSString * const kDAERequestAccountExternalIdentification = @"kDAERequestCalendarExternalIdentification";
DATAACCESSEXPRESS_EXPORT NSString * const kDAERequestAllFolderContentsUpdate = @"kDAERequestAllFolderContentsUpdate";
DATAACCESSEXPRESS_EXPORT NSString * const kDAERequestCalendarAvailability = @"kDAERequestCalendarAvailability";
DATAACCESSEXPRESS_EXPORT NSString * const kDAERequestFolderContentsUpdate = @"kDAERequestFolderContentsUpdate";
DATAACCESSEXPRESS_EXPORT NSString * const kDAERequestFolderListUpdate = @"kDAERequestFolderListUpdate";
DATAACCESSEXPRESS_EXPORT NSString * const kDAERequestGrantedDelegatesList = @"kDAERequestGrantedDelegatesList";
DATAACCESSEXPRESS_EXPORT NSString * const kDAERequestPolicyUpdate = @"kDAERequestPolicyUpdate";
DATAACCESSEXPRESS_EXPORT NSString * const kDAERequireChangedFoldersKey = @"kDAERequireChangedFoldersKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEResetCertWarnings = @"kDAEResetCertWarnings";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEResetThrottleTimers = @"kDAEResetThrottleTimers";
DATAACCESSEXPRESS_EXPORT NSString * const kDAERespondToSharedCalendar = @"kDAERespondToSharedCalendar";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEResumeMonitoringFolders = @"kDAEResumeMonitoringFolders";
DATAACCESSEXPRESS_EXPORT NSString * const kDAESearchIDKey = @"kDAESearchIDKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAESearchQueryKey = @"kDAESearchQueryKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAESearchResultsKey = @"kDAESearchResultsKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEServerContactsSearchQueryFinished = @"kDAEServerContactsSearchQueryFinished";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEServerSimulatorActionBegin = @"kDAEServerSimulatorActionBegin";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEServerSimulatorActionEnd = @"kDAEServerSimulatorActionEnd";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEServerSimulatorActionKey = @"kDAEServerSimulatorActionKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEServerSimulatorHostnameKey = @"kDAEServerSimulatorHostnameKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAESetFolderIdsThatExternalClientsCareAbout = @"kDAESetFolderIdsThatExternalClientsCareAbout";
DATAACCESSEXPRESS_EXPORT NSString * const kDAESetOfficeHours = @"kDAESetOfficeHours";
DATAACCESSEXPRESS_EXPORT NSString * const kDAESetPasswordForSubscribedCalendar = @"kDAESetPasswordForSubscribedCalendar";
DATAACCESSEXPRESS_EXPORT NSString * const kDAESharedCalendarActionIdKey = @"kDAESharedCalendarActionIdKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAESharedCalendarReponseTypeKey = @"kDAESharedCalendarReponseTypeKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAESharedCalendarResponseCalendarIDKey = @"kDAESharedCalendarResponseCalendarIDKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEStartDateKey = @"kDAEStartDateKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEStartMonitoringAgents = @"kDAEStartMonitoringAgents";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEStatusKey = @"kDAEStatusKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEStatusReportsKey = @"kDAEStatusReportsKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEStopMonitoringAgents = @"kDAEStopMonitoringAgents";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEStopMonitoringFolders = @"kDAEStopMonitoringFolders";
DATAACCESSEXPRESS_EXPORT NSString * const kDAESubCalDownloadRequestIDKey = @"kDAESubCalDownloadRequestIDKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAESubCalDownloadSummaryDataKey = @"kDAESubCalDownloadSummaryDataKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAESubCalDownloadURLKey = @"kDAESubCalDownloadURLKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAESubCalPasswordKey = @"kDAESubCalPasswordKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAESubCalUsernameKey = @"kDAESubCalUsernameKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAESuspendMonitoringFolders = @"kDAESuspendMonitoringFolders";
DATAACCESSEXPRESS_EXPORT NSString * const kDAETaskIDKey = @"kDAETaskIDKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAETotalBytesKey = @"kDAETotalBytesKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEURLStringKey = @"kDAEURLStringKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEUnpublishCalendar = @"kDAEUnpublishCalendar";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEUpdateGrantedDelegatePermissionRequest = @"kDAEUpdateGrantedDelegatePermissionRequest";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEUpdateGrantedDelegatePermissionRequestFinished = @"kDAEUpdateGrantedDelegatePermissionRequestFinished";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEUpdateGrantedDelegatePermissionRequestIDKey = @"kDAEUpdateGrantedDelegatePermissionRequestIDKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDAEUploadedBytesKey = @"kDAEUploadedBytesKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDASettingsAudienceKey = @"kDASettingsAudienceKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDASettingsBodyTypeHtml = @"HTML";
DATAACCESSEXPRESS_EXPORT NSString * const kDASettingsBodyTypeKey = @"kDASettingsBodyTypeKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDASettingsBodyTypeText = @"TEXT";
DATAACCESSEXPRESS_EXPORT NSString * const kDASettingsEnabledKey = @"kDASettingsEnabledKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDASettingsEndTimeKey = @"kDASettingsEndTimeKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDASettingsOofExternalMessageKey = @"kDASettingsOofExternalMessageKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDASettingsOofExternalStateKey = @"kDASettingsOofExternalStateKey";
DATAACCESSEXPRESS_EXPORT NSString * const kDASettingsOofInternalMessageKey = @"kDASettingsOofInternalMessageKey";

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
