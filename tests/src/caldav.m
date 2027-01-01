// CFLAGS: -Isrc/private-frameworks/CalDAV/include -Isrc/private-frameworks/CoreDAV/include -fno-objc-arc -Wall -Wextra -Werror -framework Foundation -F/System/Library/PrivateFrameworks -framework CalDAV -framework CoreDAV -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* LP64 Darling stub contract test for CalDAV.framework (MRC). */

#if !defined(__LP64__)
#error "caldav.m is LP64-only"
#endif

#import <Foundation/Foundation.h>
#import <CalDAV/CalDAV.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <libkern/OSByteOrder.h>
#include <mach-o/dyld.h>
#include <mach-o/fat.h>
#include <mach-o/loader.h>
#include <mach-o/nlist.h>
#include <objc/runtime.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#if __has_feature(objc_arc)
#error "caldav.m must be compiled with MRC (-fno-objc-arc)"
#endif

static const char *const kTail = "/CalDAV.framework/Versions/A/CalDAV";
static const uint32_t kCompatVer = 0x00010000U, kCurVer = 0x00010000U; /* 1.0.0 / 1.0.0 */

static const char *const kExpectedSyms[] = {
	"_CalDAVComplianceClass_AutoSchedule", "_CalDAVComplianceClass_CalendarAudit", "_CalDAVComplianceClass_CalendarAvailability",
	"_CalDAVComplianceClass_CalendarHomeSync", "_CalDAVComplianceClass_CalendarManagedAttachments", "_CalDAVComplianceClass_CalendarNoTimezone",
	"_CalDAVComplianceClass_CalendarQueryExtended", "_CalDAVComplianceClass_CalendarRecurrenceSplit", "_CalDAVComplianceClass_CalendarRole",
	"_CalDAVComplianceClass_ClearingPrivateComments", "_CalDAVComplianceClass_DefaultAlarms", "_CalDAVComplianceClass_InboxAvailability",
	"_CalDAVComplianceClass_LikenessPropagation", "_CalDAVComplianceClass_ManagedSubscriptionCalendars", "_CalDAVComplianceClass_PrincipalPropertySearch",
	"_CalDAVComplianceClass_PrivateComments", "_CalDAVComplianceClass_PrivateEvents", "_CalDAVComplianceClass_Proxy", "_CalDAVComplianceClass_Sharing",
	"_CalDAVComplianceClass_SharingNoScheduling", "_CalDAVComplianceClass_SubscriptionCalendars", "_CalDAVComplianceClass_SubscriptionMirroring",
	"_CalDAVComplianceClass_Telephone", "_CalDAVErrorDomain", "_CalDAVHTTPHeader_IfScheduleTagMatch", "_CalDAVHTTPHeader_ScheduleReply",
	"_CalDAVHTTPHeader_ScheduleTag", "_CalDAVPrincipalRecordType_Groups", "_CalDAVPrincipalRecordType_Locations", "_CalDAVPrincipalRecordType_Resources",
	"_CalDAVPrincipalRecordType_Users", "_CalDAVPrincipalResultType_Group", "_CalDAVPrincipalResultType_Person", "_CalDAVPrincipalResultType_Resource",
	"_CalDAVPrincipalResultType_Room", "_CalDAVPrincipalResultType_Unknown", "_CalDAVRemoveShareeItemKey", "_CalDAVRemoveShareeMuteKey", "_DAVHTTPSScheme",
	"_DAVHTTPScheme", "_OBJC_CLASS_$_CalDAVAccountPropertyRefreshOperation", "_OBJC_CLASS_$_CalDAVAddDropBoxAttachmentsTaskGroup",
	"_OBJC_CLASS_$_CalDAVAddManagedAttachmentsTaskGroup", "_OBJC_CLASS_$_CalDAVBulkUploadTaskGroup", "_OBJC_CLASS_$_CalDAVCalendarColorItem",
	"_OBJC_CLASS_$_CalDAVCalendarInfoSyncTaskGroup", "_OBJC_CLASS_$_CalDAVCalendarInfoTaskGroup", "_OBJC_CLASS_$_CalDAVCalendarItemData",
	"_OBJC_CLASS_$_CalDAVCalendarPropertyRefreshOperation", "_OBJC_CLASS_$_CalDAVCalendarQueryTask", "_OBJC_CLASS_$_CalDAVCalendarSearchTask",
	"_OBJC_CLASS_$_CalDAVCalendarServerAccessItem", "_OBJC_CLASS_$_CalDAVCalendarServerActionItem",
	"_OBJC_CLASS_$_CalDAVCalendarServerAllowedSharingModesItem", "_OBJC_CLASS_$_CalDAVCalendarServerCancelItem",
	"_OBJC_CLASS_$_CalDAVCalendarServerChangedParameterItem", "_OBJC_CLASS_$_CalDAVCalendarServerChangedPropertyItem",
	"_OBJC_CLASS_$_CalDAVCalendarServerChangesItem", "_OBJC_CLASS_$_CalDAVCalendarServerCollectionChangesElement",
	"_OBJC_CLASS_$_CalDAVCalendarServerCollectionUpdatesElement", "_OBJC_CLASS_$_CalDAVCalendarServerDeletedDetailsItem",
	"_OBJC_CLASS_$_CalDAVCalendarServerInviteItem", "_OBJC_CLASS_$_CalDAVCalendarServerInviteNotificationItem",
	"_OBJC_CLASS_$_CalDAVCalendarServerInviteReplyItem", "_OBJC_CLASS_$_CalDAVCalendarServerNotificationItem",
	"_OBJC_CLASS_$_CalDAVCalendarServerNotificationTypeItem", "_OBJC_CLASS_$_CalDAVCalendarServerOrganizerItem",
	"_OBJC_CLASS_$_CalDAVCalendarServerRecurrenceItem", "_OBJC_CLASS_$_CalDAVCalendarServerReplyItem",
	"_OBJC_CLASS_$_CalDAVCalendarServerResourceChangeDeletedElement", "_OBJC_CLASS_$_CalDAVCalendarServerResourceChangeElement",
	"_OBJC_CLASS_$_CalDAVCalendarServerResourceChangeUpdatedElement", "_OBJC_CLASS_$_CalDAVCalendarServerResourceChangedItem",
	"_OBJC_CLASS_$_CalDAVCalendarServerScheduleChangesItem", "_OBJC_CLASS_$_CalDAVCalendarServerUpdateItem", "_OBJC_CLASS_$_CalDAVCalendarServerUserItem",
	"_OBJC_CLASS_$_CalDAVCalendarSyncOperation", "_OBJC_CLASS_$_CalDAVCalendarUserAddress", "_OBJC_CLASS_$_CalDAVCalendarUserAddressItemTranslator",
	"_OBJC_CLASS_$_CalDAVCalendarUserSearchTask", "_OBJC_CLASS_$_CalDAVChecksumVersionsItem", "_OBJC_CLASS_$_CalDAVCompItem",
	"_OBJC_CLASS_$_CalDAVConcreteServerVersion", "_OBJC_CLASS_$_CalDAVContainer", "_OBJC_CLASS_$_CalDAVContainerChecksumSyncTaskGroup",
	"_OBJC_CLASS_$_CalDAVContainerMultiGetTask", "_OBJC_CLASS_$_CalDAVContainerSyncTaskGroup", "_OBJC_CLASS_$_CalDAVDeleteCalendarItemTask",
	"_OBJC_CLASS_$_CalDAVFreeBusyLookupTask", "_OBJC_CLASS_$_CalDAVGetAccountPropertiesTaskGroup", "_OBJC_CLASS_$_CalDAVGetCalendarItemTask",
	"_OBJC_CLASS_$_CalDAVGetDelegatesBaseTaskGroup", "_OBJC_CLASS_$_CalDAVGetDelegatesTaskGroup", "_OBJC_CLASS_$_CalDAVGetGrantedDelegatesTaskGroup",
	"_OBJC_CLASS_$_CalDAVGetNotificationItemTask", "_OBJC_CLASS_$_CalDAVGetOfficeHoursTaskGroup", "_OBJC_CLASS_$_CalDAVGetPrincipalEmailDetailsTaskGroup",
	"_OBJC_CLASS_$_CalDAVItemWithRecurrenceChildren", "_OBJC_CLASS_$_CalDAVMergeUploadTaskGroup", "_OBJC_CLASS_$_CalDAVMkcalendarResponseItem",
	"_OBJC_CLASS_$_CalDAVMkcalendarTask", "_OBJC_CLASS_$_CalDAVMkcalendarWithFallbackTaskGroup", "_OBJC_CLASS_$_CalDAVModifyCalendarSharingLevelTaskGroup",
	"_OBJC_CLASS_$_CalDAVModifySharedCalendarShareeListPostTask", "_OBJC_CLASS_$_CalDAVModifySharedCalendarShareeListTaskGroup",
	"_OBJC_CLASS_$_CalDAVMultiMoveWithFallbackTaskGroup", "_OBJC_CLASS_$_CalDAVMultiPutTask", "_OBJC_CLASS_$_CalDAVNotificationContainerSyncTaskGroup",
	"_OBJC_CLASS_$_CalDAVNotificationItemData", "_OBJC_CLASS_$_CalDAVOccurrenceChange", "_OBJC_CLASS_$_CalDAVOperation",
	"_OBJC_CLASS_$_CalDAVPostAuditFailureTask", "_OBJC_CLASS_$_CalDAVPostCalendarItemRecurrenceSplitTask", "_OBJC_CLASS_$_CalDAVPostCalendarItemTask",
	"_OBJC_CLASS_$_CalDAVPostStreamTask", "_OBJC_CLASS_$_CalDAVPostWithSharedAsResponse", "_OBJC_CLASS_$_CalDAVPrincipalEmailDetailsResult",
	"_OBJC_CLASS_$_CalDAVPrincipalPropertySearchTask", "_OBJC_CLASS_$_CalDAVPrincipalSearchPropertySet", "_OBJC_CLASS_$_CalDAVPrincipalSearchSupport",
	"_OBJC_CLASS_$_CalDAVPropPatchWithFallbackTaskGroup", "_OBJC_CLASS_$_CalDAVPutCalendarItemTask", "_OBJC_CLASS_$_CalDAVRecurrenceSplitAction",
	"_OBJC_CLASS_$_CalDAVRecurrenceSplitTaskGroup", "_OBJC_CLASS_$_CalDAVReplyToSharedCalendarInvitationTaskGroup", "_OBJC_CLASS_$_CalDAVReportJunkAction",
	"_OBJC_CLASS_$_CalDAVReportJunkTaskGroup", "_OBJC_CLASS_$_CalDAVResourceTypeItem", "_OBJC_CLASS_$_CalDAVRetrieveSharedCalendarShareesTaskGroup",
	"_OBJC_CLASS_$_CalDAVScheduleCalendarTranspItem", "_OBJC_CLASS_$_CalDAVScheduleChangesProperty", "_OBJC_CLASS_$_CalDAVScheduleResponseDetailsItem",
	"_OBJC_CLASS_$_CalDAVScheduleResponseItem", "_OBJC_CLASS_$_CalDAVScheduleTask", "_OBJC_CLASS_$_CalDAVServerVersion",
	"_OBJC_CLASS_$_CalDAVSetOfficeHoursTaskGroup", "_OBJC_CLASS_$_CalDAVSupportedCalendarComponentSet",
	"_OBJC_CLASS_$_CalDAVSupportedCalendarComponentSets", "_OBJC_CLASS_$_CalDAVUpdateFreeBusySetTaskGroup",
	"_OBJC_CLASS_$_CalDAVUpdateGrantedDelegatesTaskGroup", "_OBJC_CLASS_$_CalDAVUpdateOwnerItem", "_OBJC_CLASS_$_CalDAVUtils",
	"_OBJC_CLASS_$_CalendarServerVersion", "_OBJC_CLASS_$_GoogleCalDAVServerVersion", "_OBJC_CLASS_$_MobileMeCalDAVServerVersion",
	"_OBJC_CLASS_$_OracleBeehiveCalDAVServerVersion", "_OBJC_CLASS_$_YahooCalDAVServerVersion", "_OBJC_CLASS_$_iCloudCalDAVServerVersion",
	"_OBJC_METACLASS_$_CalDAVAccountPropertyRefreshOperation", "_OBJC_METACLASS_$_CalDAVAddDropBoxAttachmentsTaskGroup",
	"_OBJC_METACLASS_$_CalDAVAddManagedAttachmentsTaskGroup", "_OBJC_METACLASS_$_CalDAVBulkUploadTaskGroup", "_OBJC_METACLASS_$_CalDAVCalendarColorItem",
	"_OBJC_METACLASS_$_CalDAVCalendarInfoSyncTaskGroup", "_OBJC_METACLASS_$_CalDAVCalendarInfoTaskGroup", "_OBJC_METACLASS_$_CalDAVCalendarItemData",
	"_OBJC_METACLASS_$_CalDAVCalendarPropertyRefreshOperation", "_OBJC_METACLASS_$_CalDAVCalendarQueryTask", "_OBJC_METACLASS_$_CalDAVCalendarSearchTask",
	"_OBJC_METACLASS_$_CalDAVCalendarServerAccessItem", "_OBJC_METACLASS_$_CalDAVCalendarServerActionItem",
	"_OBJC_METACLASS_$_CalDAVCalendarServerAllowedSharingModesItem", "_OBJC_METACLASS_$_CalDAVCalendarServerCancelItem",
	"_OBJC_METACLASS_$_CalDAVCalendarServerChangedParameterItem", "_OBJC_METACLASS_$_CalDAVCalendarServerChangedPropertyItem",
	"_OBJC_METACLASS_$_CalDAVCalendarServerChangesItem", "_OBJC_METACLASS_$_CalDAVCalendarServerCollectionChangesElement",
	"_OBJC_METACLASS_$_CalDAVCalendarServerCollectionUpdatesElement", "_OBJC_METACLASS_$_CalDAVCalendarServerDeletedDetailsItem",
	"_OBJC_METACLASS_$_CalDAVCalendarServerInviteItem", "_OBJC_METACLASS_$_CalDAVCalendarServerInviteNotificationItem",
	"_OBJC_METACLASS_$_CalDAVCalendarServerInviteReplyItem", "_OBJC_METACLASS_$_CalDAVCalendarServerNotificationItem",
	"_OBJC_METACLASS_$_CalDAVCalendarServerNotificationTypeItem", "_OBJC_METACLASS_$_CalDAVCalendarServerOrganizerItem",
	"_OBJC_METACLASS_$_CalDAVCalendarServerRecurrenceItem", "_OBJC_METACLASS_$_CalDAVCalendarServerReplyItem",
	"_OBJC_METACLASS_$_CalDAVCalendarServerResourceChangeDeletedElement", "_OBJC_METACLASS_$_CalDAVCalendarServerResourceChangeElement",
	"_OBJC_METACLASS_$_CalDAVCalendarServerResourceChangeUpdatedElement", "_OBJC_METACLASS_$_CalDAVCalendarServerResourceChangedItem",
	"_OBJC_METACLASS_$_CalDAVCalendarServerScheduleChangesItem", "_OBJC_METACLASS_$_CalDAVCalendarServerUpdateItem",
	"_OBJC_METACLASS_$_CalDAVCalendarServerUserItem", "_OBJC_METACLASS_$_CalDAVCalendarSyncOperation", "_OBJC_METACLASS_$_CalDAVCalendarUserAddress",
	"_OBJC_METACLASS_$_CalDAVCalendarUserAddressItemTranslator", "_OBJC_METACLASS_$_CalDAVCalendarUserSearchTask",
	"_OBJC_METACLASS_$_CalDAVChecksumVersionsItem", "_OBJC_METACLASS_$_CalDAVCompItem", "_OBJC_METACLASS_$_CalDAVConcreteServerVersion",
	"_OBJC_METACLASS_$_CalDAVContainer", "_OBJC_METACLASS_$_CalDAVContainerChecksumSyncTaskGroup", "_OBJC_METACLASS_$_CalDAVContainerMultiGetTask",
	"_OBJC_METACLASS_$_CalDAVContainerSyncTaskGroup", "_OBJC_METACLASS_$_CalDAVDeleteCalendarItemTask", "_OBJC_METACLASS_$_CalDAVFreeBusyLookupTask",
	"_OBJC_METACLASS_$_CalDAVGetAccountPropertiesTaskGroup", "_OBJC_METACLASS_$_CalDAVGetCalendarItemTask",
	"_OBJC_METACLASS_$_CalDAVGetDelegatesBaseTaskGroup", "_OBJC_METACLASS_$_CalDAVGetDelegatesTaskGroup",
	"_OBJC_METACLASS_$_CalDAVGetGrantedDelegatesTaskGroup", "_OBJC_METACLASS_$_CalDAVGetNotificationItemTask",
	"_OBJC_METACLASS_$_CalDAVGetOfficeHoursTaskGroup", "_OBJC_METACLASS_$_CalDAVGetPrincipalEmailDetailsTaskGroup",
	"_OBJC_METACLASS_$_CalDAVItemWithRecurrenceChildren", "_OBJC_METACLASS_$_CalDAVMergeUploadTaskGroup", "_OBJC_METACLASS_$_CalDAVMkcalendarResponseItem",
	"_OBJC_METACLASS_$_CalDAVMkcalendarTask", "_OBJC_METACLASS_$_CalDAVMkcalendarWithFallbackTaskGroup",
	"_OBJC_METACLASS_$_CalDAVModifyCalendarSharingLevelTaskGroup", "_OBJC_METACLASS_$_CalDAVModifySharedCalendarShareeListPostTask",
	"_OBJC_METACLASS_$_CalDAVModifySharedCalendarShareeListTaskGroup", "_OBJC_METACLASS_$_CalDAVMultiMoveWithFallbackTaskGroup",
	"_OBJC_METACLASS_$_CalDAVMultiPutTask", "_OBJC_METACLASS_$_CalDAVNotificationContainerSyncTaskGroup", "_OBJC_METACLASS_$_CalDAVNotificationItemData",
	"_OBJC_METACLASS_$_CalDAVOccurrenceChange", "_OBJC_METACLASS_$_CalDAVOperation", "_OBJC_METACLASS_$_CalDAVPostAuditFailureTask",
	"_OBJC_METACLASS_$_CalDAVPostCalendarItemRecurrenceSplitTask", "_OBJC_METACLASS_$_CalDAVPostCalendarItemTask",
	"_OBJC_METACLASS_$_CalDAVPostStreamTask", "_OBJC_METACLASS_$_CalDAVPostWithSharedAsResponse", "_OBJC_METACLASS_$_CalDAVPrincipalEmailDetailsResult",
	"_OBJC_METACLASS_$_CalDAVPrincipalPropertySearchTask", "_OBJC_METACLASS_$_CalDAVPrincipalSearchPropertySet",
	"_OBJC_METACLASS_$_CalDAVPrincipalSearchSupport", "_OBJC_METACLASS_$_CalDAVPropPatchWithFallbackTaskGroup",
	"_OBJC_METACLASS_$_CalDAVPutCalendarItemTask", "_OBJC_METACLASS_$_CalDAVRecurrenceSplitAction", "_OBJC_METACLASS_$_CalDAVRecurrenceSplitTaskGroup",
	"_OBJC_METACLASS_$_CalDAVReplyToSharedCalendarInvitationTaskGroup", "_OBJC_METACLASS_$_CalDAVReportJunkAction",
	"_OBJC_METACLASS_$_CalDAVReportJunkTaskGroup", "_OBJC_METACLASS_$_CalDAVResourceTypeItem",
	"_OBJC_METACLASS_$_CalDAVRetrieveSharedCalendarShareesTaskGroup", "_OBJC_METACLASS_$_CalDAVScheduleCalendarTranspItem",
	"_OBJC_METACLASS_$_CalDAVScheduleChangesProperty", "_OBJC_METACLASS_$_CalDAVScheduleResponseDetailsItem",
	"_OBJC_METACLASS_$_CalDAVScheduleResponseItem", "_OBJC_METACLASS_$_CalDAVScheduleTask", "_OBJC_METACLASS_$_CalDAVServerVersion",
	"_OBJC_METACLASS_$_CalDAVSetOfficeHoursTaskGroup", "_OBJC_METACLASS_$_CalDAVSupportedCalendarComponentSet",
	"_OBJC_METACLASS_$_CalDAVSupportedCalendarComponentSets", "_OBJC_METACLASS_$_CalDAVUpdateFreeBusySetTaskGroup",
	"_OBJC_METACLASS_$_CalDAVUpdateGrantedDelegatesTaskGroup", "_OBJC_METACLASS_$_CalDAVUpdateOwnerItem", "_OBJC_METACLASS_$_CalDAVUtils",
	"_OBJC_METACLASS_$_CalendarServerVersion", "_OBJC_METACLASS_$_GoogleCalDAVServerVersion", "_OBJC_METACLASS_$_MobileMeCalDAVServerVersion",
	"_OBJC_METACLASS_$_OracleBeehiveCalDAVServerVersion", "_OBJC_METACLASS_$_YahooCalDAVServerVersion", "_OBJC_METACLASS_$_iCloudCalDAVServerVersion",
	"_cdAttributeSymbolicColor", "_cdCalendarComponentType", "_cdCalendarContentType", "_cdChecksumVersion1", "_cdChecksumVersions",
	"_cdEventAndTodoComponentType", "_cdEventComponentType", "_cdFreeBusyComponentType", "_cdJournalComponentType", "_cdPollComponentType",
	"_cdReadProxyChildSegment", "_cdTodoComponentType", "_cdWriteProxyChildSegment", "_cdXMLAllDayEventDefaultAlarm", "_cdXMLAutoprovisioned",
	"_cdXMLCalDAVCalendarData", "_cdXMLCalDAVMkcalendar", "_cdXMLCalDAVMkcalendarResponse", "_cdXMLCalDAVScheduleTag", "_cdXMLCalendarAlarm",
	"_cdXMLCalendarAvailability", "_cdXMLCalendarServerAcceptedShareeURL", "_cdXMLCalendarServerAccess", "_cdXMLCalendarServerAction",
	"_cdXMLCalendarServerAdded", "_cdXMLCalendarServerAttendee", "_cdXMLCalendarServerCalendarChanges", "_cdXMLCalendarServerCalendarNotPublic",
	"_cdXMLCalendarServerCalendarPublic", "_cdXMLCalendarServerCancel", "_cdXMLCalendarServerChangeType", "_cdXMLCalendarServerChangedBy",
	"_cdXMLCalendarServerChangedParameter", "_cdXMLCalendarServerChangedProperty", "_cdXMLCalendarServerChanges", "_cdXMLCalendarServerChildCreated",
	"_cdXMLCalendarServerChildDeleted", "_cdXMLCalendarServerChildUpdated", "_cdXMLCalendarServerCollectionChanges",
	"_cdXMLCalendarServerCollectionPublish", "_cdXMLCalendarServerCollectionUnpublish", "_cdXMLCalendarServerCollectionUpdate",
	"_cdXMLCalendarServerCommonName", "_cdXMLCalendarServerContent", "_cdXMLCalendarServerCreate", "_cdXMLCalendarServerCreated",
	"_cdXMLCalendarServerCreatedBy", "_cdXMLCalendarServerDTStamp", "_cdXMLCalendarServerDeleted", "_cdXMLCalendarServerDeletedComponent",
	"_cdXMLCalendarServerDeletedDetails", "_cdXMLCalendarServerDeletedDisplayName", "_cdXMLCalendarServerDeletedHadMoreInstances",
	"_cdXMLCalendarServerDeletedNextInstance", "_cdXMLCalendarServerDeletedSummary", "_cdXMLCalendarServerDtstamp", "_cdXMLCalendarServerGroup",
	"_cdXMLCalendarServerHostURL", "_cdXMLCalendarServerInReplyTo", "_cdXMLCalendarServerInvite", "_cdXMLCalendarServerInviteAccepted",
	"_cdXMLCalendarServerInviteDeclined", "_cdXMLCalendarServerInviteDeleted", "_cdXMLCalendarServerInviteInvalid", "_cdXMLCalendarServerInviteNoResponse",
	"_cdXMLCalendarServerInviteNotification", "_cdXMLCalendarServerInviteReply", "_cdXMLCalendarServerMaster", "_cdXMLCalendarServerNotification",
	"_cdXMLCalendarServerNotificationType", "_cdXMLCalendarServerOrganizer", "_cdXMLCalendarServerPrePublishURL", "_cdXMLCalendarServerPublishCalendar",
	"_cdXMLCalendarServerRead", "_cdXMLCalendarServerReadProxyFor", "_cdXMLCalendarServerReadWrite", "_cdXMLCalendarServerReadWriteSchedule",
	"_cdXMLCalendarServerRecipient", "_cdXMLCalendarServerRecurrence", "_cdXMLCalendarServerRecurrenceID", "_cdXMLCalendarServerRemove",
	"_cdXMLCalendarServerRemoved", "_cdXMLCalendarServerReply", "_cdXMLCalendarServerRequestStatus", "_cdXMLCalendarServerResource",
	"_cdXMLCalendarServerResourceChanged", "_cdXMLCalendarServerScheduleChanges", "_cdXMLCalendarServerScheduleResponse", "_cdXMLCalendarServerSet",
	"_cdXMLCalendarServerShare", "_cdXMLCalendarServerSharedAs", "_cdXMLCalendarServerSharedOwner", "_cdXMLCalendarServerSharedURL",
	"_cdXMLCalendarServerSummary", "_cdXMLCalendarServerUID", "_cdXMLCalendarServerUnpublishCalendar", "_cdXMLCalendarServerUpdate",
	"_cdXMLCalendarServerUpdated", "_cdXMLCalendarServerUpdatedBy", "_cdXMLCalendarServerUser", "_cdXMLCalendarServerWriteProxyFor",
	"_cdXMLCalendarUserSearchReport", "_cdXMLCalendarUserType", "_cdXMLContext", "_cdXMLFirstName", "_cdXMLLanguageCode", "_cdXMLLastName",
	"_cdXMLLocationCode", "_cdXMLRecordType", "_cdXMLSearchToken", "_cdXMLSupportedCalendarComponentSets", "_cdXMLTimedEventDefaultAlarm",
	"_kCalDAVDoesNotSupportCalendarCreation", "_kCalDAVServerTypeKey", "_kCalDAVServerVersionKey", "_kCalendarServerType", "_kGoogleCalDAVServerType",
	"_kMobileMeCalDAVServerType", "_kOracleBeehiveCalDAVServerType", "_kUnknownCalDAVServerType", "_kUnknownCalDAVServerVersion",
	"_kYahooCalDAVServerType", "_kiCloudCalDAVServerType",
};

static const struct { const char *sym; const char *val; } kExpectedStrings[] = {
	{"CalDAVComplianceClass_AutoSchedule", "calendar-auto-schedule"}, {"CalDAVComplianceClass_CalendarAudit", "calendar-audit"},
	{"CalDAVComplianceClass_CalendarAvailability", "calendar-availability"}, {"CalDAVComplianceClass_CalendarHomeSync", "calendarserver-home-sync"},
	{"CalDAVComplianceClass_CalendarManagedAttachments", "calendar-managed-attachments"},
	{"CalDAVComplianceClass_CalendarNoTimezone", "calendar-no-timezone"}, {"CalDAVComplianceClass_CalendarQueryExtended", "calendar-query-extended"},
	{"CalDAVComplianceClass_CalendarRecurrenceSplit", "calendarserver-recurrence-split"}, {"CalDAVComplianceClass_CalendarRole", "calendar-role"},
	{"CalDAVComplianceClass_ClearingPrivateComments", "calendarserver-clearing-private-comments"},
	{"CalDAVComplianceClass_DefaultAlarms", "calendar-default-alarms"}, {"CalDAVComplianceClass_InboxAvailability", "inbox-availability"},
	{"CalDAVComplianceClass_LikenessPropagation", "calendarserver-recurrence-split"},
	{"CalDAVComplianceClass_ManagedSubscriptionCalendars", "calendarserver-managed-subscribed"},
	{"CalDAVComplianceClass_PrincipalPropertySearch", "calendarserver-principal-property-search"},
	{"CalDAVComplianceClass_PrivateComments", "calendarserver-private-comments"}, {"CalDAVComplianceClass_PrivateEvents", "calendarserver-private-events"},
	{"CalDAVComplianceClass_Proxy", "calendar-proxy"}, {"CalDAVComplianceClass_Sharing", "calendarserver-sharing"},
	{"CalDAVComplianceClass_SharingNoScheduling", "calendarserver-sharing-no-scheduling"},
	{"CalDAVComplianceClass_SubscriptionCalendars", "calendarserver-subscribed"},
	{"CalDAVComplianceClass_SubscriptionMirroring", "calendarserver-subscribed-mirror"},
	{"CalDAVComplianceClass_Telephone", "caldavserver-supports-telephone"}, {"CalDAVErrorDomain", "CalDAVErrorDomain"},
	{"CalDAVHTTPHeader_IfScheduleTagMatch", "If-Schedule-Tag-Match"}, {"CalDAVHTTPHeader_ScheduleReply", "Schedule-Reply"},
	{"CalDAVHTTPHeader_ScheduleTag", "Schedule-Tag"}, {"CalDAVPrincipalRecordType_Groups", "groups"}, {"CalDAVPrincipalRecordType_Locations", "locations"},
	{"CalDAVPrincipalRecordType_Resources", "resources"}, {"CalDAVPrincipalRecordType_Users", "users"}, {"CalDAVPrincipalResultType_Group", "GROUP"},
	{"CalDAVPrincipalResultType_Person", "INDIVIDUAL"}, {"CalDAVPrincipalResultType_Resource", "RESOURCE"}, {"CalDAVPrincipalResultType_Room", "ROOM"},
	{"CalDAVPrincipalResultType_Unknown", "UNKNOWN"}, {"CalDAVRemoveShareeItemKey", "CalDAVRemoveShareeItemKey"},
	{"CalDAVRemoveShareeMuteKey", "CalDAVRemoveShareeMuteKey"}, {"DAVHTTPSScheme", "https"}, {"DAVHTTPScheme", "http"},
	{"cdAttributeSymbolicColor", "symbolic-color"}, {"cdCalendarComponentType", "VCALENDAR"}, {"cdCalendarContentType", "text/calendar"},
	{"cdChecksumVersion1", "checksum-v1"}, {"cdChecksumVersions", "checksum-versions"}, {"cdEventAndTodoComponentType", "VEVENT+VTODO"},
	{"cdEventComponentType", "VEVENT"}, {"cdFreeBusyComponentType", "VFREEBUSY"}, {"cdJournalComponentType", "VJOURNAL"}, {"cdPollComponentType", "VPOLL"},
	{"cdReadProxyChildSegment", "calendar-proxy-read/"}, {"cdTodoComponentType", "VTODO"}, {"cdWriteProxyChildSegment", "calendar-proxy-write/"},
	{"cdXMLAllDayEventDefaultAlarm", "default-alarm-vevent-date"}, {"cdXMLAutoprovisioned", "autoprovisioned"},
	{"cdXMLCalDAVCalendarData", "calendar-data"}, {"cdXMLCalDAVMkcalendar", "mkcalendar"}, {"cdXMLCalDAVMkcalendarResponse", "mkcalendar-response"},
	{"cdXMLCalDAVScheduleTag", "schedule-tag"}, {"cdXMLCalendarAlarm", "calendar-alarm"}, {"cdXMLCalendarAvailability", "calendar-availability"},
	{"cdXMLCalendarServerAcceptedShareeURL", "accepted-sharee-url"}, {"cdXMLCalendarServerAccess", "access"}, {"cdXMLCalendarServerAction", "action"},
	{"cdXMLCalendarServerAdded", "added"}, {"cdXMLCalendarServerAttendee", "attendee"}, {"cdXMLCalendarServerCalendarChanges", "calendar-changes"},
	{"cdXMLCalendarServerCalendarNotPublic", "calendar-not-public"}, {"cdXMLCalendarServerCalendarPublic", "calendar-public"},
	{"cdXMLCalendarServerCancel", "cancel"}, {"cdXMLCalendarServerChangeType", "change-type"}, {"cdXMLCalendarServerChangedBy", "changed-by"},
	{"cdXMLCalendarServerChangedParameter", "changed-parameter"}, {"cdXMLCalendarServerChangedProperty", "changed-property"},
	{"cdXMLCalendarServerChanges", "changes"}, {"cdXMLCalendarServerChildCreated", "child-created"}, {"cdXMLCalendarServerChildDeleted", "child-deleted"},
	{"cdXMLCalendarServerChildUpdated", "child-updated"}, {"cdXMLCalendarServerCollectionChanges", "collection-changes"},
	{"cdXMLCalendarServerCollectionPublish", "collection-publish"}, {"cdXMLCalendarServerCollectionUnpublish", "collection-unpublish"},
	{"cdXMLCalendarServerCollectionUpdate", "collection-update"}, {"cdXMLCalendarServerCommonName", "common-name"},
	{"cdXMLCalendarServerContent", "content"}, {"cdXMLCalendarServerCreate", "create"}, {"cdXMLCalendarServerCreated", "created"},
	{"cdXMLCalendarServerCreatedBy", "created-by"}, {"cdXMLCalendarServerDTStamp", "dtstamp"}, {"cdXMLCalendarServerDeleted", "deleted"},
	{"cdXMLCalendarServerDeletedComponent", "deleted-component"}, {"cdXMLCalendarServerDeletedDetails", "deleted-details"},
	{"cdXMLCalendarServerDeletedDisplayName", "deleted-displayname"}, {"cdXMLCalendarServerDeletedHadMoreInstances", "deleted-had-more-instances"},
	{"cdXMLCalendarServerDeletedNextInstance", "deleted-next-instance"}, {"cdXMLCalendarServerDeletedSummary", "deleted-summary"},
	{"cdXMLCalendarServerDtstamp", "dtstamp"}, {"cdXMLCalendarServerGroup", "group"}, {"cdXMLCalendarServerHostURL", "hosturl"},
	{"cdXMLCalendarServerInReplyTo", "in-reply-to"}, {"cdXMLCalendarServerInvite", "invite"}, {"cdXMLCalendarServerInviteAccepted", "invite-accepted"},
	{"cdXMLCalendarServerInviteDeclined", "invite-declined"}, {"cdXMLCalendarServerInviteDeleted", "invite-deleted"},
	{"cdXMLCalendarServerInviteInvalid", "invite-invalid"}, {"cdXMLCalendarServerInviteNoResponse", "invite-noresponse"},
	{"cdXMLCalendarServerInviteNotification", "invite-notification"}, {"cdXMLCalendarServerInviteReply", "invite-reply"},
	{"cdXMLCalendarServerMaster", "master"}, {"cdXMLCalendarServerNotification", "notification"},
	{"cdXMLCalendarServerNotificationType", "notificationtype"}, {"cdXMLCalendarServerOrganizer", "organizer"},
	{"cdXMLCalendarServerPrePublishURL", "pre-publish-url"}, {"cdXMLCalendarServerPublishCalendar", "publish-calendar"},
	{"cdXMLCalendarServerRead", "read"}, {"cdXMLCalendarServerReadProxyFor", "calendar-proxy-read-for"}, {"cdXMLCalendarServerReadWrite", "read-write"},
	{"cdXMLCalendarServerReadWriteSchedule", "read-write-schedule"}, {"cdXMLCalendarServerRecipient", "recipient"},
	{"cdXMLCalendarServerRecurrence", "recurrence"}, {"cdXMLCalendarServerRecurrenceID", "recurrenceid"}, {"cdXMLCalendarServerRemove", "remove"},
	{"cdXMLCalendarServerRemoved", "removed"}, {"cdXMLCalendarServerReply", "reply"}, {"cdXMLCalendarServerRequestStatus", "request-status"},
	{"cdXMLCalendarServerResource", "resource"}, {"cdXMLCalendarServerResourceChanged", "resource-changed"},
	{"cdXMLCalendarServerScheduleChanges", "schedule-changes"}, {"cdXMLCalendarServerScheduleResponse", "schedule-response"},
	{"cdXMLCalendarServerSet", "set"}, {"cdXMLCalendarServerShare", "share"}, {"cdXMLCalendarServerSharedAs", "shared-as"},
	{"cdXMLCalendarServerSharedOwner", "shared-owner"}, {"cdXMLCalendarServerSharedURL", "shared-url"}, {"cdXMLCalendarServerSummary", "summary"},
	{"cdXMLCalendarServerUID", "uid"}, {"cdXMLCalendarServerUnpublishCalendar", "unpublish-calendar"}, {"cdXMLCalendarServerUpdate", "update"},
	{"cdXMLCalendarServerUpdated", "updated"}, {"cdXMLCalendarServerUpdatedBy", "updated-by"}, {"cdXMLCalendarServerUser", "user"},
	{"cdXMLCalendarServerWriteProxyFor", "calendar-proxy-write-for"}, {"cdXMLCalendarUserSearchReport", "calendarserver-principal-search"},
	{"cdXMLCalendarUserType", "calendar-user-type"}, {"cdXMLContext", "context"}, {"cdXMLFirstName", "first-name"}, {"cdXMLLanguageCode", "language-code"},
	{"cdXMLLastName", "last-name"}, {"cdXMLLocationCode", "location-code"}, {"cdXMLRecordType", "record-type"}, {"cdXMLSearchToken", "search-token"},
	{"cdXMLSupportedCalendarComponentSets", "supported-calendar-component-sets"}, {"cdXMLTimedEventDefaultAlarm", "default-alarm-vevent-datetime"},
	{"kCalDAVDoesNotSupportCalendarCreation", "kCalDAVDoesNotSupportCalendarCreation"}, {"kCalDAVServerTypeKey", "CalDAVServerType"},
	{"kCalDAVServerVersionKey", "CalDAVServerVersion"}, {"kCalendarServerType", "CalendarServer"}, {"kGoogleCalDAVServerType", "Google"},
	{"kMobileMeCalDAVServerType", "MobileMe"}, {"kOracleBeehiveCalDAVServerType", "Oracle Beehive"}, {"kUnknownCalDAVServerType", "Unknown"},
	{"kYahooCalDAVServerType", "Yahoo"}, {"kiCloudCalDAVServerType", "iCloud"},
};

enum {
	kExpectedCount = (int)(sizeof(kExpectedSyms) / sizeof(kExpectedSyms[0])),
	kStringCount = (int)(sizeof(kExpectedStrings) / sizeof(kExpectedStrings[0])),
	kClassCount = 108,
};

static int ends_with(const char *s, const char *suf) {
	size_t n = s ? strlen(s) : 0, m = suf ? strlen(suf) : 0;
	return s && suf && n >= m && strcmp(s + (n - m), suf) == 0;
}
static int dup2_eintr(int a, int b) { int rc; do { rc = dup2(a, b); } while (rc < 0 && errno == EINTR); return rc; }
static int cmp_strp(const void *a, const void *b) { return strcmp(*(const char *const *)a, *(const char *const *)b); }

static int dylib_name(const struct load_command *lc, const char **out)
{
	if (lc->cmdsize < sizeof(struct dylib_command)) return -1;
	uint32_t noff = ((const struct dylib_command *)lc)->dylib.name.offset;
	if (noff < sizeof(struct dylib_command) || noff >= lc->cmdsize) return -1;
	const char *name = (const char *)lc + noff;
	if (!memchr(name, '\0', (size_t)(lc->cmdsize - noff))) return -1;
	*out = name;
	return 0;
}

static int select_slice(const uint8_t *buf, size_t sz, const struct mach_header_64 *loaded,
                        const uint8_t **out_base, size_t *out_sz)
{
	if (sz < sizeof(struct mach_header_64)) return -1;
	uint32_t magic; memcpy(&magic, buf, sizeof(magic));
	if (magic == MH_MAGIC_64) {
		if ((((const struct mach_header_64 *)buf)->cputype & CPU_ARCH_ABI64) == 0) return -1;
		*out_base = buf; *out_sz = sz; return 0;
	}
	if (magic != FAT_CIGAM || sz < sizeof(struct fat_header)) return -1;
	uint32_t nfat = OSSwapBigToHostInt32(((const struct fat_header *)buf)->nfat_arch);
	if (nfat > (sz - sizeof(struct fat_header)) / sizeof(struct fat_arch)) return -1;
	const struct fat_arch *fa = (const struct fat_arch *)(buf + sizeof(struct fat_header));
	int found = 0;
	for (uint32_t i = 0; i < nfat; ++i) {
		cpu_type_t ct = (cpu_type_t)OSSwapBigToHostInt32(fa[i].cputype);
		cpu_subtype_t cs = (cpu_subtype_t)OSSwapBigToHostInt32(fa[i].cpusubtype);
		if ((ct & CPU_ARCH_ABI64) == 0) { fprintf(stderr, "FAIL fat: non-64-bit slice\n"); return -1; }
		if (ct == loaded->cputype && (cs & ~CPU_SUBTYPE_MASK) == (loaded->cpusubtype & ~CPU_SUBTYPE_MASK)) {
			uint32_t off = OSSwapBigToHostInt32(fa[i].offset), ssz = OSSwapBigToHostInt32(fa[i].size);
			if (off > sz || ssz > sz - off || ssz < sizeof(struct mach_header_64)) return -1;
			*out_base = buf + off; *out_sz = ssz; found = 1;
		}
	}
	return found ? 0 : -1;
}

static int is_adhoc_sig(const uint8_t *base, size_t sz, uint32_t off, uint32_t dsz)
{
	if (off > sz || dsz > sz - off || dsz < 12) return 0;
	const uint8_t *sb = base + off;
	uint32_t magic, len, cnt;
	memcpy(&magic, sb, 4); memcpy(&len, sb + 4, 4); memcpy(&cnt, sb + 8, 4);
	magic = OSSwapBigToHostInt32(magic); len = OSSwapBigToHostInt32(len); cnt = OSSwapBigToHostInt32(cnt);
	if (magic != 0xfade0cc0U || len < 12 || len > dsz || cnt > (len - 12) / 8) return 0;
	for (uint32_t i = 0; i < cnt; ++i) {
		uint32_t btype, boff;
		memcpy(&btype, sb + 12 + i * 8, 4); memcpy(&boff, sb + 16 + i * 8, 4);
		btype = OSSwapBigToHostInt32(btype); boff = OSSwapBigToHostInt32(boff);
		if (btype != 0 || boff > len || len - boff < 16) continue;
		uint32_t cm, cl, cf;
		memcpy(&cm, sb + boff, 4); memcpy(&cl, sb + boff + 4, 4); memcpy(&cf, sb + boff + 12, 4);
		cm = OSSwapBigToHostInt32(cm); cl = OSSwapBigToHostInt32(cl); cf = OSSwapBigToHostInt32(cf);
		return cm == 0xfade0c02U && cl >= 16 && cl <= len - boff && (cf & 0x2U) != 0;
	}
	return 0;
}

static int check_macho(const uint8_t *base, size_t sz)
{
	const struct mach_header_64 *mh = (const struct mach_header_64 *)base;
	if (sz < sizeof(*mh) || mh->magic != MH_MAGIC_64 || mh->sizeofcmds > sz - sizeof(*mh)) { fprintf(stderr, "FAIL macho: header\n"); return 1; }
	uint32_t off = 0, id_n = 0, load_n = 0, extra_n = 0, sym_n = 0, dysym_n = 0, csig_n = 0, csig_ok = 0;
	uint32_t has_sys = 0, has_objc = 0, has_fnd = 0, has_ext = 0, nextdef = 0;
	struct symtab_command st = {0};
	const uint8_t *cmds = base + sizeof(*mh);
	int f = 0;
	for (uint32_t i = 0; i < mh->ncmds; ++i) {
		if (mh->sizeofcmds - off < sizeof(struct load_command)) { fprintf(stderr, "FAIL macho: trunc lc\n"); return f + 1; }
		const struct load_command *lc = (const struct load_command *)(cmds + off);
		if (lc->cmdsize < sizeof(struct load_command) || lc->cmdsize > mh->sizeofcmds - off) { fprintf(stderr, "FAIL macho: bad cmdsize\n"); return f + 1; }
		if (lc->cmd == LC_ID_DYLIB) {
			++id_n; const char *nm = NULL;
			const struct dylib_command *dc = (const struct dylib_command *)lc;
			if (dylib_name(lc, &nm) != 0 || !ends_with(nm, kTail) ||
			    dc->dylib.compatibility_version != kCompatVer || dc->dylib.current_version != kCurVer) { fprintf(stderr, "FAIL macho: bad LC_ID_DYLIB\n"); ++f; }
		} else if (lc->cmd == LC_LOAD_DYLIB || lc->cmd == LC_LOAD_WEAK_DYLIB || lc->cmd == LC_REEXPORT_DYLIB ||
		           lc->cmd == LC_LOAD_UPWARD_DYLIB || lc->cmd == LC_LAZY_LOAD_DYLIB) {
			const char *nm = NULL;
			if (dylib_name(lc, &nm) != 0) { fprintf(stderr, "FAIL macho: bad dylib name\n"); ++f; }
			else if (lc->cmd != LC_LOAD_DYLIB) { fprintf(stderr, "FAIL macho: non-LOAD dep %s\n", nm); ++extra_n; }
			else {
				++load_n;
				if (ends_with(nm, "/libSystem.B.dylib") || strcmp(nm, "libSystem.B.dylib") == 0) ++has_sys;
				else if (ends_with(nm, "/libobjc.A.dylib") || strcmp(nm, "libobjc.A.dylib") == 0) ++has_objc;
				else if (strstr(nm, "/Foundation.framework/") && ends_with(nm, "/Foundation")) ++has_fnd;
				else if (strstr(nm, "/CoreDAV.framework/") && ends_with(nm, "/CoreDAV")) ++has_ext;
				else { fprintf(stderr, "FAIL macho: unexpected dep %s\n", nm); ++f; }
			}
		} else if (lc->cmd == LC_SYMTAB && lc->cmdsize >= sizeof(st)) { ++sym_n; memcpy(&st, lc, sizeof(st)); }
		else if (lc->cmd == LC_DYSYMTAB && lc->cmdsize >= sizeof(struct dysymtab_command)) { ++dysym_n; nextdef = ((const struct dysymtab_command *)lc)->nextdefsym; }
		else if (lc->cmd == LC_CODE_SIGNATURE) {
			++csig_n;
			if (lc->cmdsize >= sizeof(struct linkedit_data_command)) {
				const struct linkedit_data_command *cs = (const struct linkedit_data_command *)lc;
				if (is_adhoc_sig(base, sz, cs->dataoff, cs->datasize)) ++csig_ok;
			}
		}
		off += lc->cmdsize;
	}
	if (off != mh->sizeofcmds || id_n != 1 || extra_n != 0 || load_n != 4 || has_sys != 1 || has_objc != 1 ||
	    has_fnd != 1 || has_ext != 1 || sym_n != 1 || dysym_n != 1 || nextdef != kExpectedCount || csig_n != 1 || csig_ok != 1) {
		fprintf(stderr, "FAIL macho: id=%u load=%u(%u,%u,%u,%u) extra=%u nextdef=%u csig=%u/%u\n",
		        id_n, load_n, has_sys, has_objc, has_fnd, has_ext, extra_n, nextdef, csig_ok, csig_n);
		return f + 1;
	}
	if (st.symoff > sz || st.nsyms > (sz - st.symoff) / sizeof(struct nlist_64) ||
	    st.stroff > sz || st.strsize > sz - st.stroff) { fprintf(stderr, "FAIL symtab bounds\n"); return f + 1; }
	const struct nlist_64 *syms = (const struct nlist_64 *)(base + st.symoff);
	const char *strtab = (const char *)(base + st.stroff);
	const char *found[kExpectedCount + 1]; int count = 0;
	for (uint32_t i = 0; i < st.nsyms; ++i) {
		if ((syms[i].n_type & (N_STAB | N_PEXT | N_TYPE | N_EXT)) != (N_SECT | N_EXT)) continue;
		uint32_t sx = syms[i].n_un.n_strx;
		if (sx >= st.strsize || !memchr(strtab + sx, '\0', st.strsize - sx)) { fprintf(stderr, "FAIL strx\n"); return f + 1; }
		const char *nm = strtab + sx;
		if (strstr(nm, "_OBJC_IVAR_")) { fprintf(stderr, "FAIL ivar leak %s\n", nm); ++f; }
		if (count < kExpectedCount + 1) found[count] = nm;
		++count;
	}
	if (count != kExpectedCount) { fprintf(stderr, "FAIL export count=%d\n", count); return f + 1; }
	qsort(found, (size_t)count, sizeof(found[0]), cmp_strp);
	for (int i = 0; i < kExpectedCount; ++i)
		if (strcmp(found[i], kExpectedSyms[i]) != 0) { fprintf(stderr, "FAIL exp[%d]=%s\n", i, found[i]); ++f; }
	return f;
}

static int check_sym_owner(const void *addr, const void *fbase, const char *sym)
{
	Dl_info di; memset(&di, 0, sizeof(di));
	if (!addr || dladdr(addr, &di) == 0 || di.dli_fbase != fbase || di.dli_saddr != addr ||
	    !di.dli_sname || strcmp(di.dli_sname, sym) != 0) { fprintf(stderr, "FAIL dladdr %s\n", sym); return 1; }
	return 0;
}

static int check_nsstring(void *h, const void *fbase, const char *sym, const char *expected_utf8)
{
	void *p = dlsym(h, sym);
	if (check_sym_owner(p, fbase, sym) != 0) return 1;
	NSString *val = *(NSString * const *)p, *exp = [NSString stringWithUTF8String:expected_utf8];
	Dl_info di; memset(&di, 0, sizeof(di));
	if (!val || ![val isKindOfClass:[NSString class]] || ![val isEqualToString:exp] ||
	    dladdr((const void *)val, &di) == 0 || di.dli_fbase != fbase) { fprintf(stderr, "FAIL nsstring %s\n", sym); return 1; }
	return 0;
}

static int count_substr(const char *hay, const char *needle) {
	int n = 0; size_t nl = strlen(needle);
	for (const char *p = hay; nl > 0 && (p = strstr(p, needle)) != NULL; p += nl) ++n;
	return n;
}

static int check_fwd_pipe(id target, SEL sel, int is_direct, const char *cname)
{
	int sfd = -1, pfd[2] = {-1, -1}, threw = 0, after1 = 0, after2 = 0, rfail = 0;
	void *ret1 = (void *)(uintptr_t)0x1, *ret2 = (void *)(uintptr_t)0x1;
	NSMethodSignature *sig = [target methodSignatureForSelector:sel];
	if (!sig || [sig methodReturnLength] != sizeof(void *)) { fprintf(stderr, "FAIL sig %s\n", cname); return 1; }
	NSInvocation *inv = [NSInvocation invocationWithMethodSignature:sig];
	if (!inv) { fprintf(stderr, "FAIL inv %s\n", cname); return 1; }
	[inv setSelector:sel]; [inv setTarget:target];
	if (fflush(stderr) != 0 || (sfd = dup(STDERR_FILENO)) < 0 || pipe(pfd) != 0 || dup2_eintr(pfd[1], STDERR_FILENO) < 0) {
		if (sfd >= 0) close(sfd); if (pfd[0] >= 0) close(pfd[0]); if (pfd[1] >= 0) close(pfd[1]);
		fprintf(stderr, "FAIL pipe setup %s\n", cname); return 1;
	}
	close(pfd[1]);
	@try {
		[inv setReturnValue:&ret1]; errno = EACCES;
		if (is_direct) { [target forwardInvocation:inv]; after1 = errno; [inv getReturnValue:&ret1]; }
		else { ret1 = (void *)[target performSelector:sel]; after1 = errno; }
		[inv setReturnValue:&ret2]; errno = EACCES;
		if (is_direct) { [target forwardInvocation:inv]; after2 = errno; [inv getReturnValue:&ret2]; }
		else { ret2 = (void *)[target performSelector:sel]; after2 = errno; }
	} @catch (NSException *e) { (void)e; threw = 1; }
	fflush(stderr); clearerr(stderr);
	int rrc = dup2_eintr(sfd, STDERR_FILENO); close(sfd);
	char cap[4096] = {0}, chunk[4096]; size_t total = 0;
	if (rrc >= 0) {
		for (;;) {
			ssize_t n = read(pfd[0], chunk, sizeof(chunk));
			if (n < 0) { if (errno == EINTR) continue; rfail = 1; break; }
			if (n == 0) break;
			if (total < sizeof(cap) - 1) {
				size_t take = (size_t)n < (sizeof(cap) - 1) - total ? (size_t)n : (sizeof(cap) - 1) - total;
				memcpy(cap + total, chunk, take); total += take; cap[total] = '\0';
			}
		}
	}
	close(pfd[0]);
	char tag[256]; snprintf(tag, sizeof(tag), "Stub called: %s in %s\n", sel_getName(sel), cname);
	int hits = count_substr(cap, tag);
	if (rrc < 0 || rfail || threw || ret1 != NULL || ret2 != NULL ||
	    (is_direct && (after1 != EACCES || after2 != EACCES)) || hits != 2) {
		fprintf(stderr, "FAIL pipe %s dir=%d hits=%d threw=%d ret=%p/%p errno=%d/%d\n", tag, is_direct, hits, threw, ret1, ret2, after1, after2);
		return 1;
	}
	return 0;
}

static int check_fwd_closed(id target, SEL sel, int is_direct, const char *label)
{
	int sfd = -1, threw = 0, after = 0;
	if (fflush(stderr) != 0 || (sfd = dup(STDERR_FILENO)) < 0) { fprintf(stderr, "FAIL dup %s\n", label); return 1; }
	NSMethodSignature *sig = [target methodSignatureForSelector:sel];
	if (!sig || [sig methodReturnLength] != sizeof(void *)) { close(sfd); fprintf(stderr, "FAIL sig %s\n", label); return 1; }
	NSInvocation *inv = [NSInvocation invocationWithMethodSignature:sig];
	if (!inv) { close(sfd); fprintf(stderr, "FAIL inv %s\n", label); return 1; }
	[inv setSelector:sel]; [inv setTarget:target];
	void *ret = (void *)(uintptr_t)0x1; [inv setReturnValue:&ret];
	close(STDERR_FILENO);
	@try {
		errno = EACCES;
		if (is_direct) { [target forwardInvocation:inv]; after = errno; [inv getReturnValue:&ret]; }
		else { ret = (void *)[target performSelector:sel]; after = errno; }
	} @catch (NSException *e) { (void)e; threw = 1; }
	clearerr(stderr);
	int rrc = dup2_eintr(sfd, STDERR_FILENO), rerr = errno;
	close(sfd);
	if (rrc < 0) { printf("FAIL closed %s restore errno=%d\n", label, rerr); fflush(stdout); return 1; }
	if (threw || ret != NULL || (is_direct && after != EACCES)) {
		fprintf(stderr, "FAIL closed %s threw=%d ret=%p errno=%d\n", label, threw, ret, after); return 1;
	}
	return 0;
}

// The classes that do not derive from NSObject directly.
static const struct { const char *name; const char *super; } kSupers[] = {
	{"CalDAVAccountPropertyRefreshOperation", "CalDAVOperation"},
	{"CalDAVAddDropBoxAttachmentsTaskGroup", "CoreDAVTaskGroup"},
	{"CalDAVAddManagedAttachmentsTaskGroup", "CoreDAVTaskGroup"},
	{"CalDAVBulkUploadTaskGroup", "CoreDAVBulkUploadTaskGroup"},
	{"CalDAVCalendarColorItem", "CoreDAVItem"},
	{"CalDAVCalendarInfoSyncTaskGroup", "CoreDAVContainerInfoSyncTaskGroup"},
	{"CalDAVCalendarInfoTaskGroup", "CoreDAVContainerInfoTaskGroup"},
	{"CalDAVCalendarItemData", "CoreDAVLeafDataPayload"},
	{"CalDAVCalendarPropertyRefreshOperation", "CalDAVOperation"},
	{"CalDAVCalendarQueryTask", "CoreDAVPropFindTask"},
	{"CalDAVCalendarSearchTask", "CoreDAVTask"},
	{"CalDAVCalendarServerAccessItem", "CoreDAVItem"},
	{"CalDAVCalendarServerActionItem", "CoreDAVItem"},
	{"CalDAVCalendarServerAllowedSharingModesItem", "CoreDAVItem"},
	{"CalDAVCalendarServerCancelItem", "CalDAVItemWithRecurrenceChildren"},
	{"CalDAVCalendarServerChangedParameterItem", "CoreDAVItemWithNoChildren"},
	{"CalDAVCalendarServerChangedPropertyItem", "CoreDAVItem"},
	{"CalDAVCalendarServerChangesItem", "CoreDAVItem"},
	{"CalDAVCalendarServerCollectionChangesElement", "CalDAVCalendarServerResourceChangeElement"},
	{"CalDAVCalendarServerCollectionUpdatesElement", "CalDAVCalendarServerResourceChangeElement"},
	{"CalDAVCalendarServerDeletedDetailsItem", "CoreDAVItem"},
	{"CalDAVCalendarServerInviteItem", "CoreDAVItem"},
	{"CalDAVCalendarServerInviteNotificationItem", "CoreDAVItem"},
	{"CalDAVCalendarServerInviteReplyItem", "CoreDAVItem"},
	{"CalDAVCalendarServerNotificationItem", "CoreDAVItem"},
	{"CalDAVCalendarServerNotificationTypeItem", "CoreDAVItem"},
	{"CalDAVCalendarServerOrganizerItem", "CoreDAVItem"},
	{"CalDAVCalendarServerRecurrenceItem", "CoreDAVItem"},
	{"CalDAVCalendarServerReplyItem", "CalDAVItemWithRecurrenceChildren"},
	{"CalDAVCalendarServerResourceChangeDeletedElement", "CalDAVCalendarServerResourceChangeElement"},
	{"CalDAVCalendarServerResourceChangeElement", "CoreDAVItemWithHrefChildItem"},
	{"CalDAVCalendarServerResourceChangeUpdatedElement", "CalDAVCalendarServerResourceChangeElement"},
	{"CalDAVCalendarServerResourceChangedItem", "CoreDAVItem"},
	{"CalDAVCalendarServerScheduleChangesItem", "CoreDAVItem"},
	{"CalDAVCalendarServerUpdateItem", "CalDAVItemWithRecurrenceChildren"},
	{"CalDAVCalendarServerUserItem", "CoreDAVItem"},
	{"CalDAVCalendarSyncOperation", "CalDAVOperation"},
	{"CalDAVCalendarUserSearchTask", "CoreDAVPropertyFindBaseTask"},
	{"CalDAVChecksumVersionsItem", "CoreDAVItem"},
	{"CalDAVCompItem", "CoreDAVItem"},
	{"CalDAVConcreteServerVersion", "CalDAVServerVersion"},
	{"CalDAVContainer", "CoreDAVContainer"},
	{"CalDAVContainerChecksumSyncTaskGroup", "CalDAVContainerSyncTaskGroup"},
	{"CalDAVContainerMultiGetTask", "CoreDAVContainerMultiGetTask"},
	{"CalDAVContainerSyncTaskGroup", "CoreDAVContainerSyncTaskGroup"},
	{"CalDAVDeleteCalendarItemTask", "CoreDAVDeleteTask"},
	{"CalDAVFreeBusyLookupTask", "CalDAVScheduleTask"},
	{"CalDAVGetAccountPropertiesTaskGroup", "CoreDAVGetAccountPropertiesTaskGroup"},
	{"CalDAVGetCalendarItemTask", "CoreDAVGetTask"},
	{"CalDAVGetDelegatesBaseTaskGroup", "CoreDAVTaskGroup"},
	{"CalDAVGetDelegatesTaskGroup", "CalDAVGetDelegatesBaseTaskGroup"},
	{"CalDAVGetGrantedDelegatesTaskGroup", "CalDAVGetDelegatesBaseTaskGroup"},
	{"CalDAVGetNotificationItemTask", "CoreDAVGetTask"},
	{"CalDAVGetOfficeHoursTaskGroup", "CoreDAVTaskGroup"},
	{"CalDAVGetPrincipalEmailDetailsTaskGroup", "CoreDAVTaskGroup"},
	{"CalDAVItemWithRecurrenceChildren", "CoreDAVItem"},
	{"CalDAVMergeUploadTaskGroup", "CoreDAVTaskGroup"},
	{"CalDAVMkcalendarResponseItem", "CoreDAVItem"},
	{"CalDAVMkcalendarTask", "CoreDAVTask"},
	{"CalDAVMkcalendarWithFallbackTaskGroup", "CoreDAVTaskGroup"},
	{"CalDAVModifyCalendarSharingLevelTaskGroup", "CoreDAVTaskGroup"},
	{"CalDAVModifySharedCalendarShareeListPostTask", "CoreDAVPostTask"},
	{"CalDAVModifySharedCalendarShareeListTaskGroup", "CoreDAVTaskGroup"},
	{"CalDAVMultiMoveWithFallbackTaskGroup", "CoreDAVMultiMoveWithFallbackTaskGroup"},
	{"CalDAVMultiPutTask", "CoreDAVMultiPutTask"},
	{"CalDAVNotificationContainerSyncTaskGroup", "CoreDAVContainerSyncTaskGroup"},
	{"CalDAVNotificationItemData", "CoreDAVLeafDataPayload"},
	{"CalDAVOperation", "CoreDAVTaskGroup"},
	{"CalDAVPostAuditFailureTask", "CoreDAVPostTask"},
	{"CalDAVPostCalendarItemRecurrenceSplitTask", "CoreDAVPropertyFindBaseTask"},
	{"CalDAVPostCalendarItemTask", "CoreDAVPostTask"},
	{"CalDAVPostStreamTask", "CoreDAVPostTask"},
	{"CalDAVPostWithSharedAsResponse", "CoreDAVPostTask"},
	{"CalDAVPrincipalPropertySearchTask", "CoreDAVPrincipalPropertySearchTask"},
	{"CalDAVPropPatchWithFallbackTaskGroup", "CoreDAVTaskGroup"},
	{"CalDAVPutCalendarItemTask", "CoreDAVPutTask"},
	{"CalDAVRecurrenceSplitTaskGroup", "CoreDAVTaskGroup"},
	{"CalDAVReplyToSharedCalendarInvitationTaskGroup", "CoreDAVTaskGroup"},
	{"CalDAVReportJunkTaskGroup", "CoreDAVTaskGroup"},
	{"CalDAVResourceTypeItem", "CoreDAVResourceTypeItem"},
	{"CalDAVRetrieveSharedCalendarShareesTaskGroup", "CoreDAVTaskGroup"},
	{"CalDAVScheduleCalendarTranspItem", "CoreDAVItem"},
	{"CalDAVScheduleResponseDetailsItem", "CoreDAVItem"},
	{"CalDAVScheduleResponseItem", "CoreDAVItem"},
	{"CalDAVScheduleTask", "CoreDAVPostTask"},
	{"CalDAVSetOfficeHoursTaskGroup", "CoreDAVTaskGroup"},
	{"CalDAVSupportedCalendarComponentSet", "CoreDAVItem"},
	{"CalDAVSupportedCalendarComponentSets", "CoreDAVItem"},
	{"CalDAVUpdateFreeBusySetTaskGroup", "CoreDAVTaskGroup"},
	{"CalDAVUpdateGrantedDelegatesTaskGroup", "CoreDAVTaskGroup"},
	{"CalDAVUpdateOwnerItem", "CoreDAVItem"},
	{"CalendarServerVersion", "CalDAVConcreteServerVersion"},
	{"GoogleCalDAVServerVersion", "CalDAVConcreteServerVersion"},
	{"MobileMeCalDAVServerVersion", "CalDAVConcreteServerVersion"},
	{"OracleBeehiveCalDAVServerVersion", "CalDAVConcreteServerVersion"},
	{"YahooCalDAVServerVersion", "CalDAVConcreteServerVersion"},
	{"iCloudCalDAVServerVersion", "CalDAVConcreteServerVersion"},
};

static int check_class(void *h, const void *fbase, const char *name)
{
	Class cls = objc_getClass(name);
	const char *super = "NSObject";
	for (size_t i = 0; i < sizeof(kSupers) / sizeof(kSupers[0]); ++i)
		if (strcmp(kSupers[i].name, name) == 0) super = kSupers[i].super;
	if (!cls || NSClassFromString([NSString stringWithUTF8String:name]) != cls ||
	    !class_getSuperclass(cls) || strcmp(class_getName(class_getSuperclass(cls)), super) != 0) { fprintf(stderr, "FAIL class %s\n", name); return 1; }
	char csym[128], msym[128];
	snprintf(csym, sizeof(csym), "OBJC_CLASS_$_%s", name); snprintf(msym, sizeof(msym), "OBJC_METACLASS_$_%s", name);
	void *cp = dlsym(h, csym), *mp = dlsym(h, msym);
	int f = check_sym_owner(cp, fbase, csym) + check_sym_owner(mp, fbase, msym);
	if ((Class)cp != cls || (Class)mp != object_getClass(cls)) { fprintf(stderr, "FAIL class sym mismatch %s\n", name); ++f; }
	unsigned int ivc = 0; Ivar *iv = class_copyIvarList(cls, &ivc); free(iv);
	if (ivc != 0) { fprintf(stderr, "FAIL ivars %s=%u\n", name, ivc); ++f; }
	id inst = [[cls alloc] init];
	if (!inst || object_getClass(inst) != cls) { if (inst) [inst release]; fprintf(stderr, "FAIL alloc %s\n", name); return f + 1; }
	f += check_fwd_pipe((id)cls, NSSelectorFromString(@"caldavPipeClsDirSel"), 1, name) + check_fwd_pipe((id)cls, NSSelectorFromString(@"caldavPipeClsIndSel"), 0, name);
	f += check_fwd_pipe(inst, NSSelectorFromString(@"caldavPipeInstDirSel"), 1, name) + check_fwd_pipe(inst, NSSelectorFromString(@"caldavPipeInstIndSel"), 0, name);
	f += check_fwd_closed((id)cls, NSSelectorFromString(@"caldavClosedClsDirSel"), 1, name) + check_fwd_closed((id)cls, NSSelectorFromString(@"caldavClosedClsIndSel"), 0, name);
	f += check_fwd_closed(inst, NSSelectorFromString(@"caldavClosedInstDirSel"), 1, name) + check_fwd_closed(inst, NSSelectorFromString(@"caldavClosedInstIndSel"), 0, name);
	[inst release];
	return f;
}

int main(void)
{
	@autoreleasepool {
		const char *path = NULL; const struct mach_header_64 *hdr = NULL;
		for (uint32_t i = 0; i < _dyld_image_count(); ++i) {
			const char *nm = _dyld_get_image_name(i);
			if (ends_with(nm, kTail)) { path = nm; hdr = (const struct mach_header_64 *)_dyld_get_image_header(i); break; }
		}
		if (!path || !hdr) { fprintf(stderr, "FAIL image not loaded\n"); return 1; }
		int fd = open(path, O_RDONLY); struct stat st;
		if (fd < 0 || fstat(fd, &st) != 0 || st.st_size <= 0) { if (fd >= 0) close(fd); fprintf(stderr, "FAIL open\n"); return 1; }
		size_t fsz = (size_t)st.st_size; uint8_t *buf = malloc(fsz);
		if (!buf || pread(fd, buf, fsz, 0) != (ssize_t)fsz) { free(buf); close(fd); fprintf(stderr, "FAIL read\n"); return 1; }
		close(fd);
		const uint8_t *sb = NULL; size_t ss = 0;
		int f = select_slice(buf, fsz, hdr, &sb, &ss) == 0 ? check_macho(sb, ss) : 1;
		free(buf);
		(void)dlerror();
		void *h = dlopen(path, RTLD_LAZY | RTLD_NOLOAD);
		if (!h || dlerror()) { fprintf(stderr, "FAIL dlopen\n"); return 1; }
		for (int i = 0; i < kExpectedCount; ++i) f += check_sym_owner(dlsym(h, kExpectedSyms[i] + 1), hdr, kExpectedSyms[i] + 1);
		for (int i = 0; i < kStringCount; ++i) f += check_nsstring(h, hdr, kExpectedStrings[i].sym, kExpectedStrings[i].val);
		int classes = 0;
		for (int i = 0; i < kExpectedCount; ++i) {
			if (strncmp(kExpectedSyms[i], "_OBJC_CLASS_$_", 14) != 0) continue;
			f += check_class(h, hdr, kExpectedSyms[i] + 14); ++classes;
		}
		if (classes != kClassCount) { fprintf(stderr, "FAIL class table\n"); ++f; }
		dlclose(h);
		if (f != 0) { fprintf(stderr, "FAIL caldav_test: %d\n", f); return 1; }
		printf("PASS: caldav_test\n");
		return 0;
	}
}
