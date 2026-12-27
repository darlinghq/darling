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
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAECalendarAvailabilityRequestFinished;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAECalendarAvailabilityRequestIDKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAECalendarAvailabilityRequestReturnedResults;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAECalendarAvailabilityResultsKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAECalendarDirectorySearchExceededResultLimitKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAECalendarDirectorySearchFinished;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAECalendarDirectorySearchIDKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAECalendarDirectorySearchRecordTypesKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAECalendarDirectorySearchResultLimitKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAECalendarDirectorySearchResultsKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAECalendarDirectorySearchReturnedResults;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAECalendarDirectorySearchTermsKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAECalendarShareResponseFinished;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAECancelCalendarAvailabilityRequest;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAECancelCalendarDirectorySearch;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAECancelDownloadSubscribedCalendar;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAECancelDownloadingAttachment;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAECancelGrantedDelegatesListRequest;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAECancelPublish;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAECancelServerContactsSearch;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAECheckSubscribedCalendarIsJunk;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAECheckSubscribedCalendarIsJunkFinished;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAECheckSubscribedCalendarIsJunkIdKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAECheckSubscribedCalendarJunkStatusKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEContinueMovePublishedCalendar;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEDataclassesBitmaskKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEDownloadSubscribedCalendar;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEDownloadSubscribedCalendarFinished;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEDownloadSubscribedCalendarPasswordRequired;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEDownloadSubscribedCalendarProgress;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEDownloadedBytesKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEEndDateKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEErrorDataKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEFetchHolidayCalendars;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEFetchHolidayCalendarsFinished;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEFetchHolidayCalendarsIdKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEFetchHolidayCalendarsResultsKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEFetchHolidayCalendarsResults_FetchResultsKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEFetchHolidayCalendarsRetryThrottleTime;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEFetchHolidayCalendarsReturnedResults;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEFetchOfficeHours;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEFillOutEASTimeZoneInfo;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEFolderChangeDataKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEFolderChangeFinished;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEFolderIDKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEFolderIDsKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEFolderNameKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEFolderSyncItemsCountKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEFoldersUpdated;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEGetActiveSyncDeviceIdentifier;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEGetCurrentPolicyKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEGetStatusReports;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEGetStatusReportsFromClient;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEGrantedDelegateKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEGrantedDelegatesListRequestFinished;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEGrantedDelegatesListRequestIDKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEGrantedDelegatesListResultsKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEGroupExpansionFinished;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEGroupExpansionIDKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEGroupExpansionPrincipalPathKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEHandleAccountChange;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEHandleAccountChangeDataKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEHandleURL;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEIgnoredEventIDKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEInvalidAccountIDKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEIsOofSettingsSupported;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEIsOofSupportedKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEIsUserRequestedKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAELogDataAccessStatus;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEManageCalDAVServerSimulator;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEMeetingRequestDatasKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEMeetingRequestIdsToClearKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEMeetingRequestIdsToSoftClearKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEMessageNameKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEMonitoredFolderIdsAddedKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEMonitoredFolderIdsDeletedKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEMonitoredFolderIdsTagKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEMovePublishedCalendar;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEMovePublishedCalendarUnpublishFailed;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEOfficeHoursDataKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEOfficeHoursRequestFinished;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEOfficeHoursRequestIdKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEOofIsUpdateKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEOofRequestIDKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEOofSettings;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEOofSettingsFinished;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEOofSettingsRequestKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEOofSettingsResultKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEOpenServerContactsSearch;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEPerformCalendarDirectorySearch;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEPerformGroupExpansion;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEPersistentMonitoringKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEPolicyErrorCodeKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEPolicyKeyChanged;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEPolicyKeyKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEProcessFolderChange;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEProcessMeetingRequests;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEPubCalBaseURLKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEPubCalCalendarNameKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEPubCalCalendarUUIDKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEPubCalOldPublishedURLKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEPubCalOptionsKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEPubCalPasswordKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEPubCalPublishedURLKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEPubCalRequestIDKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEPubCalShouldContinueKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEPubCalUsernameKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEPublishCalendar;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEPublishFinished;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEPublishProgressed;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAERegisterForInterrogation;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAERemoveStoresForAccountWithID;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEReportFolderItemsSyncResult;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEReportSharedCalendarAsJunk;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEReportSubscribedCalendarAsJunk;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAERequestAccountExternalIdentification;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAERequestAllFolderContentsUpdate;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAERequestCalendarAvailability;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAERequestFolderContentsUpdate;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAERequestFolderListUpdate;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAERequestGrantedDelegatesList;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAERequestPolicyUpdate;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAERequireChangedFoldersKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEResetCertWarnings;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEResetThrottleTimers;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAERespondToSharedCalendar;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEResumeMonitoringFolders;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAESearchIDKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAESearchQueryKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAESearchResultsKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEServerContactsSearchQueryFinished;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEServerSimulatorActionBegin;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEServerSimulatorActionEnd;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEServerSimulatorActionKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEServerSimulatorHostnameKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAESetFolderIdsThatExternalClientsCareAbout;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAESetOfficeHours;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAESetPasswordForSubscribedCalendar;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAESharedCalendarActionIdKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAESharedCalendarReponseTypeKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAESharedCalendarResponseCalendarIDKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEStartDateKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEStartMonitoringAgents;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEStatusKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEStatusReportsKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEStopMonitoringAgents;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEStopMonitoringFolders;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAESubCalDownloadRequestIDKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAESubCalDownloadSummaryDataKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAESubCalDownloadURLKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAESubCalPasswordKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAESubCalUsernameKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAESuspendMonitoringFolders;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAETaskIDKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAETotalBytesKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEURLStringKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEUnpublishCalendar;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEUpdateGrantedDelegatePermissionRequest;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEUpdateGrantedDelegatePermissionRequestFinished;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEUpdateGrantedDelegatePermissionRequestIDKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAEUploadedBytesKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDASettingsAudienceKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDASettingsBodyTypeHtml;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDASettingsBodyTypeKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDASettingsBodyTypeText;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDASettingsEnabledKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDASettingsEndTimeKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDASettingsOofExternalMessageKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDASettingsOofExternalStateKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDASettingsOofInternalMessageKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDASettingsOofKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDASettingsOofMessagesKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDASettingsOofStateKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDASettingsReplyMessageKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDASettingsStartTimeKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAStatusReportAccountType;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAStatusReportAverageHBI;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAStatusReportDisplayName;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAStatusReportDownloadedElements;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAStatusReportFailedNetworkRequests;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAStatusReportFailedProtocolRequests;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAStatusReportFalseMoreAvailableCount;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAStatusReportLastFailureDate;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAStatusReportLastSuccessDate;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAStatusReportPersistentUUID;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAStatusReportPingGoingOutNotification;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAStatusReportPingNewDataWaitingToBeSyncedNotification;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAStatusReportPingReceivedNetworkTrafficNotification;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAStatusReportProtocolVersion;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAStatusReportSuccessfulRequests;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAStatusReportSyncingAllowed;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAStatusReportTimeInNetworking;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAStatusReportTimeSpan;
DATAACCESSEXPRESS_EXPORT extern NSString * const kDAStatusReportUploadedElements;
DATAACCESSEXPRESS_EXPORT extern NSString * const kEASParsingLogEnabledKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kMessageSearchAllOrNone;
DATAACCESSEXPRESS_EXPORT extern NSString * const kMessageSearchBodyType;
DATAACCESSEXPRESS_EXPORT extern NSString * const kMessageSearchCollectionID;
DATAACCESSEXPRESS_EXPORT extern NSString * const kMessageSearchDeepTraversal;
DATAACCESSEXPRESS_EXPORT extern NSString * const kMessageSearchMIMESupport;
DATAACCESSEXPRESS_EXPORT extern NSString * const kMessageSearchPredicateKeyAttachment;
DATAACCESSEXPRESS_EXPORT extern NSString * const kMessageSearchPredicateKeyBCC;
DATAACCESSEXPRESS_EXPORT extern NSString * const kMessageSearchPredicateKeyCC;
DATAACCESSEXPRESS_EXPORT extern NSString * const kMessageSearchPredicateKeyCategory;
DATAACCESSEXPRESS_EXPORT extern NSString * const kMessageSearchPredicateKeyDateReceived;
DATAACCESSEXPRESS_EXPORT extern NSString * const kMessageSearchPredicateKeyDateSent;
DATAACCESSEXPRESS_EXPORT extern NSString * const kMessageSearchPredicateKeyFreeText;
DATAACCESSEXPRESS_EXPORT extern NSString * const kMessageSearchPredicateKeyFrom;
DATAACCESSEXPRESS_EXPORT extern NSString * const kMessageSearchPredicateKeyHasAttachment;
DATAACCESSEXPRESS_EXPORT extern NSString * const kMessageSearchPredicateKeyIsRead;
DATAACCESSEXPRESS_EXPORT extern NSString * const kMessageSearchPredicateKeyParticipants;
DATAACCESSEXPRESS_EXPORT extern NSString * const kMessageSearchPredicateKeyRecipients;
DATAACCESSEXPRESS_EXPORT extern NSString * const kMessageSearchPredicateKeySubject;
DATAACCESSEXPRESS_EXPORT extern NSString * const kMessageSearchPredicateKeyTo;
DATAACCESSEXPRESS_EXPORT extern NSString * const kMessageSearchPriorToDate;
DATAACCESSEXPRESS_EXPORT extern NSString * const kMessageSearchRebuildResults;
DATAACCESSEXPRESS_EXPORT extern NSString * const kMessageSearchTruncationSize;
DATAACCESSEXPRESS_EXPORT extern NSString * const kSearchRangeLengthKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kSearchRangeLocKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kSearchResultsDataKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kSearchStringKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kSearchTimeLimitKey;
DATAACCESSEXPRESS_EXPORT extern NSString * const kSubCalICSDataActorErrorDomain;
DATAACCESSEXPRESS_EXPORT extern NSString * const kSubCalRefreshTaskErrorDomain;
DATAACCESSEXPRESS_EXPORT extern NSString * const kSubCalURLRequestErrorDomain;
DATAACCESSEXPRESS_EXPORT extern NSString * const kSubCalValidationTaskErrorDomain;

/* GUESS: signatures unknown. */
DATAACCESSEXPRESS_EXPORT void *DACPLoggingAddCustomLogConfiguration(void);
DATAACCESSEXPRESS_EXPORT void *DACPLoggingAddCustomLogFile(void);
DATAACCESSEXPRESS_EXPORT void *DACPLoggingAppendDataToLogFile(void);
DATAACCESSEXPRESS_EXPORT void *DACPLoggingCustomMaxConsoleLevel(void);
DATAACCESSEXPRESS_EXPORT void *DACPLoggingCustomMaxLogFileLevel(void);
DATAACCESSEXPRESS_EXPORT void *DACPLoggingFlush(void);
DATAACCESSEXPRESS_EXPORT void *DACPLoggingSetCustomCreateConsoleLogFormatBlock(void);
DATAACCESSEXPRESS_EXPORT void *DACPLoggingSetCustomCreateFileLogFormatBlock(void);
DATAACCESSEXPRESS_EXPORT void *DACPLoggingSetCustomMaxConsoleLevel(void);
DATAACCESSEXPRESS_EXPORT void *DACPLoggingSetCustomMaxLogFileLevel(void);
DATAACCESSEXPRESS_EXPORT void *DACPLoggingSlurpFileIntoLogFile(void);
DATAACCESSEXPRESS_EXPORT void *DACustomLogDirectory(void);
DATAACCESSEXPRESS_EXPORT void *DAECalendarAvailabilityTypeAsString(void);
DATAACCESSEXPRESS_EXPORT void *DALogSimulateCrashReport(void);
DATAACCESSEXPRESS_EXPORT void *DALoggingwithCategory(void);
DATAACCESSEXPRESS_EXPORT void *DAMigrateLogsIfNeeded(void);
DATAACCESSEXPRESS_EXPORT void *DAShouldLogPassword(void);
DATAACCESSEXPRESS_EXPORT void *_CPLog_to_os_log_type(void);
DATAACCESSEXPRESS_EXPORT void *_DACPLoggingCustomMaxConsoleLevel(void);
DATAACCESSEXPRESS_EXPORT void *_DACPLoggingCustomMaxLogFileLevel(void);
DATAACCESSEXPRESS_EXPORT void *_DANewLog(void);
DATAACCESSEXPRESS_EXPORT void *getDALogLevel(void);
DATAACCESSEXPRESS_EXPORT void *getDAOutputLevel(void);
DATAACCESSEXPRESS_EXPORT void *setDALogLevel(void);
DATAACCESSEXPRESS_EXPORT void *setDALogOutputLevel(void);
DATAACCESSEXPRESS_EXPORT void *shouldDALogAtLevel(void);

/* GUESS: data by the page the probe saw or by the name (see PROVENANCE.md); type and value. */
DATAACCESSEXPRESS_EXPORT extern const char * const DataAccessDaemonShutdownRequestNoteName;
DATAACCESSEXPRESS_EXPORT extern const int _DACPLoggingMaxAcceptedLevel;
DATAACCESSEXPRESS_EXPORT extern const char * const kBehaviorOptionsChangedNotification;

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
