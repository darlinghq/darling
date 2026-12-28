/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <CalDAV/CalDAV.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "CalDAV.m must be compiled with MRC (-fno-objc-arc)"
#endif

CALDAV_EXPORT NSString * const CalDAVComplianceClass_AutoSchedule = @"calendar-auto-schedule";
CALDAV_EXPORT NSString * const CalDAVComplianceClass_CalendarAudit = @"calendar-audit";
CALDAV_EXPORT NSString * const CalDAVComplianceClass_CalendarAvailability = @"calendar-availability";
CALDAV_EXPORT NSString * const CalDAVComplianceClass_CalendarHomeSync = @"calendarserver-home-sync";
CALDAV_EXPORT NSString * const CalDAVComplianceClass_CalendarManagedAttachments = @"calendar-managed-attachments";
CALDAV_EXPORT NSString * const CalDAVComplianceClass_CalendarNoTimezone = @"calendar-no-timezone";
CALDAV_EXPORT NSString * const CalDAVComplianceClass_CalendarQueryExtended = @"calendar-query-extended";
CALDAV_EXPORT NSString * const CalDAVComplianceClass_CalendarRecurrenceSplit = @"calendarserver-recurrence-split";
CALDAV_EXPORT NSString * const CalDAVComplianceClass_CalendarRole = @"calendar-role";
CALDAV_EXPORT NSString * const CalDAVComplianceClass_ClearingPrivateComments = @"calendarserver-clearing-private-comments";
CALDAV_EXPORT NSString * const CalDAVComplianceClass_DefaultAlarms = @"calendar-default-alarms";
CALDAV_EXPORT NSString * const CalDAVComplianceClass_InboxAvailability = @"inbox-availability";
CALDAV_EXPORT NSString * const CalDAVComplianceClass_LikenessPropagation = @"calendarserver-recurrence-split";
CALDAV_EXPORT NSString * const CalDAVComplianceClass_ManagedSubscriptionCalendars = @"calendarserver-managed-subscribed";
CALDAV_EXPORT NSString * const CalDAVComplianceClass_PrincipalPropertySearch = @"calendarserver-principal-property-search";
CALDAV_EXPORT NSString * const CalDAVComplianceClass_PrivateComments = @"calendarserver-private-comments";
CALDAV_EXPORT NSString * const CalDAVComplianceClass_PrivateEvents = @"calendarserver-private-events";
CALDAV_EXPORT NSString * const CalDAVComplianceClass_Proxy = @"calendar-proxy";
CALDAV_EXPORT NSString * const CalDAVComplianceClass_Sharing = @"calendarserver-sharing";
CALDAV_EXPORT NSString * const CalDAVComplianceClass_SharingNoScheduling = @"calendarserver-sharing-no-scheduling";
CALDAV_EXPORT NSString * const CalDAVComplianceClass_SubscriptionCalendars = @"calendarserver-subscribed";
CALDAV_EXPORT NSString * const CalDAVComplianceClass_SubscriptionMirroring = @"calendarserver-subscribed-mirror";
CALDAV_EXPORT NSString * const CalDAVComplianceClass_Telephone = @"caldavserver-supports-telephone";
CALDAV_EXPORT NSString * const CalDAVErrorDomain = @"CalDAVErrorDomain";
CALDAV_EXPORT NSString * const CalDAVHTTPHeader_IfScheduleTagMatch = @"If-Schedule-Tag-Match";
CALDAV_EXPORT NSString * const CalDAVHTTPHeader_ScheduleReply = @"Schedule-Reply";
CALDAV_EXPORT NSString * const CalDAVHTTPHeader_ScheduleTag = @"Schedule-Tag";
CALDAV_EXPORT NSString * const CalDAVPrincipalRecordType_Groups = @"groups";
CALDAV_EXPORT NSString * const CalDAVPrincipalRecordType_Locations = @"locations";
CALDAV_EXPORT NSString * const CalDAVPrincipalRecordType_Resources = @"resources";
CALDAV_EXPORT NSString * const CalDAVPrincipalRecordType_Users = @"users";
CALDAV_EXPORT NSString * const CalDAVPrincipalResultType_Group = @"GROUP";
CALDAV_EXPORT NSString * const CalDAVPrincipalResultType_Person = @"INDIVIDUAL";
CALDAV_EXPORT NSString * const CalDAVPrincipalResultType_Resource = @"RESOURCE";
CALDAV_EXPORT NSString * const CalDAVPrincipalResultType_Room = @"ROOM";
CALDAV_EXPORT NSString * const CalDAVPrincipalResultType_Unknown = @"UNKNOWN";
CALDAV_EXPORT NSString * const CalDAVRemoveShareeItemKey = @"CalDAVRemoveShareeItemKey";
CALDAV_EXPORT NSString * const CalDAVRemoveShareeMuteKey = @"CalDAVRemoveShareeMuteKey";
CALDAV_EXPORT NSString * const DAVHTTPSScheme = @"https";
CALDAV_EXPORT NSString * const DAVHTTPScheme = @"http";
CALDAV_EXPORT NSString * const cdAttributeSymbolicColor = @"symbolic-color";
CALDAV_EXPORT NSString * const cdCalendarComponentType = @"VCALENDAR";
CALDAV_EXPORT NSString * const cdCalendarContentType = @"text/calendar";
CALDAV_EXPORT NSString * const cdChecksumVersion1 = @"checksum-v1";
CALDAV_EXPORT NSString * const cdChecksumVersions = @"checksum-versions";
CALDAV_EXPORT NSString * const cdEventAndTodoComponentType = @"VEVENT+VTODO";
CALDAV_EXPORT NSString * const cdEventComponentType = @"VEVENT";
CALDAV_EXPORT NSString * const cdFreeBusyComponentType = @"VFREEBUSY";
CALDAV_EXPORT NSString * const cdJournalComponentType = @"VJOURNAL";
CALDAV_EXPORT NSString * const cdPollComponentType = @"VPOLL";
CALDAV_EXPORT NSString * const cdReadProxyChildSegment = @"calendar-proxy-read/";
CALDAV_EXPORT NSString * const cdTodoComponentType = @"VTODO";
CALDAV_EXPORT NSString * const cdWriteProxyChildSegment = @"calendar-proxy-write/";
CALDAV_EXPORT NSString * const cdXMLAllDayEventDefaultAlarm = @"default-alarm-vevent-date";
CALDAV_EXPORT NSString * const cdXMLAutoprovisioned = @"autoprovisioned";
CALDAV_EXPORT NSString * const cdXMLCalDAVCalendarData = @"calendar-data";
CALDAV_EXPORT NSString * const cdXMLCalDAVMkcalendar = @"mkcalendar";
CALDAV_EXPORT NSString * const cdXMLCalDAVMkcalendarResponse = @"mkcalendar-response";
CALDAV_EXPORT NSString * const cdXMLCalDAVScheduleTag = @"schedule-tag";
CALDAV_EXPORT NSString * const cdXMLCalendarAlarm = @"calendar-alarm";
CALDAV_EXPORT NSString * const cdXMLCalendarAvailability = @"calendar-availability";
CALDAV_EXPORT NSString * const cdXMLCalendarServerAcceptedShareeURL = @"accepted-sharee-url";
CALDAV_EXPORT NSString * const cdXMLCalendarServerAccess = @"access";
CALDAV_EXPORT NSString * const cdXMLCalendarServerAction = @"action";
CALDAV_EXPORT NSString * const cdXMLCalendarServerAdded = @"added";
CALDAV_EXPORT NSString * const cdXMLCalendarServerAttendee = @"attendee";
CALDAV_EXPORT NSString * const cdXMLCalendarServerCalendarChanges = @"calendar-changes";
CALDAV_EXPORT NSString * const cdXMLCalendarServerCalendarNotPublic = @"calendar-not-public";
CALDAV_EXPORT NSString * const cdXMLCalendarServerCalendarPublic = @"calendar-public";
CALDAV_EXPORT NSString * const cdXMLCalendarServerCancel = @"cancel";
CALDAV_EXPORT NSString * const cdXMLCalendarServerChangeType = @"change-type";
CALDAV_EXPORT NSString * const cdXMLCalendarServerChangedBy = @"changed-by";
CALDAV_EXPORT NSString * const cdXMLCalendarServerChangedParameter = @"changed-parameter";
CALDAV_EXPORT NSString * const cdXMLCalendarServerChangedProperty = @"changed-property";
CALDAV_EXPORT NSString * const cdXMLCalendarServerChanges = @"changes";
CALDAV_EXPORT NSString * const cdXMLCalendarServerChildCreated = @"child-created";
CALDAV_EXPORT NSString * const cdXMLCalendarServerChildDeleted = @"child-deleted";
CALDAV_EXPORT NSString * const cdXMLCalendarServerChildUpdated = @"child-updated";
CALDAV_EXPORT NSString * const cdXMLCalendarServerCollectionChanges = @"collection-changes";
CALDAV_EXPORT NSString * const cdXMLCalendarServerCollectionPublish = @"collection-publish";
CALDAV_EXPORT NSString * const cdXMLCalendarServerCollectionUnpublish = @"collection-unpublish";
CALDAV_EXPORT NSString * const cdXMLCalendarServerCollectionUpdate = @"collection-update";
CALDAV_EXPORT NSString * const cdXMLCalendarServerCommonName = @"common-name";
CALDAV_EXPORT NSString * const cdXMLCalendarServerContent = @"content";
CALDAV_EXPORT NSString * const cdXMLCalendarServerCreate = @"create";
CALDAV_EXPORT NSString * const cdXMLCalendarServerCreated = @"created";
CALDAV_EXPORT NSString * const cdXMLCalendarServerCreatedBy = @"created-by";
CALDAV_EXPORT NSString * const cdXMLCalendarServerDTStamp = @"dtstamp";
CALDAV_EXPORT NSString * const cdXMLCalendarServerDeleted = @"deleted";
CALDAV_EXPORT NSString * const cdXMLCalendarServerDeletedComponent = @"deleted-component";
CALDAV_EXPORT NSString * const cdXMLCalendarServerDeletedDetails = @"deleted-details";
CALDAV_EXPORT NSString * const cdXMLCalendarServerDeletedDisplayName = @"deleted-displayname";
CALDAV_EXPORT NSString * const cdXMLCalendarServerDeletedHadMoreInstances = @"deleted-had-more-instances";
CALDAV_EXPORT NSString * const cdXMLCalendarServerDeletedNextInstance = @"deleted-next-instance";
CALDAV_EXPORT NSString * const cdXMLCalendarServerDeletedSummary = @"deleted-summary";
CALDAV_EXPORT NSString * const cdXMLCalendarServerDtstamp = @"dtstamp";
CALDAV_EXPORT NSString * const cdXMLCalendarServerGroup = @"group";
CALDAV_EXPORT NSString * const cdXMLCalendarServerHostURL = @"hosturl";
CALDAV_EXPORT NSString * const cdXMLCalendarServerInReplyTo = @"in-reply-to";
CALDAV_EXPORT NSString * const cdXMLCalendarServerInvite = @"invite";
CALDAV_EXPORT NSString * const cdXMLCalendarServerInviteAccepted = @"invite-accepted";
CALDAV_EXPORT NSString * const cdXMLCalendarServerInviteDeclined = @"invite-declined";
CALDAV_EXPORT NSString * const cdXMLCalendarServerInviteDeleted = @"invite-deleted";
CALDAV_EXPORT NSString * const cdXMLCalendarServerInviteInvalid = @"invite-invalid";
CALDAV_EXPORT NSString * const cdXMLCalendarServerInviteNoResponse = @"invite-noresponse";
CALDAV_EXPORT NSString * const cdXMLCalendarServerInviteNotification = @"invite-notification";
CALDAV_EXPORT NSString * const cdXMLCalendarServerInviteReply = @"invite-reply";
CALDAV_EXPORT NSString * const cdXMLCalendarServerMaster = @"master";
CALDAV_EXPORT NSString * const cdXMLCalendarServerNotification = @"notification";
CALDAV_EXPORT NSString * const cdXMLCalendarServerNotificationType = @"notificationtype";
CALDAV_EXPORT NSString * const cdXMLCalendarServerOrganizer = @"organizer";
CALDAV_EXPORT NSString * const cdXMLCalendarServerPrePublishURL = @"pre-publish-url";
CALDAV_EXPORT NSString * const cdXMLCalendarServerPublishCalendar = @"publish-calendar";
CALDAV_EXPORT NSString * const cdXMLCalendarServerRead = @"read";
CALDAV_EXPORT NSString * const cdXMLCalendarServerReadProxyFor = @"calendar-proxy-read-for";
CALDAV_EXPORT NSString * const cdXMLCalendarServerReadWrite = @"read-write";
CALDAV_EXPORT NSString * const cdXMLCalendarServerReadWriteSchedule = @"read-write-schedule";
CALDAV_EXPORT NSString * const cdXMLCalendarServerRecipient = @"recipient";
CALDAV_EXPORT NSString * const cdXMLCalendarServerRecurrence = @"recurrence";
CALDAV_EXPORT NSString * const cdXMLCalendarServerRecurrenceID = @"recurrenceid";
CALDAV_EXPORT NSString * const cdXMLCalendarServerRemove = @"remove";
CALDAV_EXPORT NSString * const cdXMLCalendarServerRemoved = @"removed";
CALDAV_EXPORT NSString * const cdXMLCalendarServerReply = @"reply";
CALDAV_EXPORT NSString * const cdXMLCalendarServerRequestStatus = @"request-status";
CALDAV_EXPORT NSString * const cdXMLCalendarServerResource = @"resource";
CALDAV_EXPORT NSString * const cdXMLCalendarServerResourceChanged = @"resource-changed";
CALDAV_EXPORT NSString * const cdXMLCalendarServerScheduleChanges = @"schedule-changes";
CALDAV_EXPORT NSString * const cdXMLCalendarServerScheduleResponse = @"schedule-response";
CALDAV_EXPORT NSString * const cdXMLCalendarServerSet = @"set";
CALDAV_EXPORT NSString * const cdXMLCalendarServerShare = @"share";
CALDAV_EXPORT NSString * const cdXMLCalendarServerSharedAs = @"shared-as";
CALDAV_EXPORT NSString * const cdXMLCalendarServerSharedOwner = @"shared-owner";
CALDAV_EXPORT NSString * const cdXMLCalendarServerSharedURL = @"shared-url";
CALDAV_EXPORT NSString * const cdXMLCalendarServerSummary = @"summary";
CALDAV_EXPORT NSString * const cdXMLCalendarServerUID = @"uid";
CALDAV_EXPORT NSString * const cdXMLCalendarServerUnpublishCalendar = @"unpublish-calendar";
CALDAV_EXPORT NSString * const cdXMLCalendarServerUpdate = @"update";
CALDAV_EXPORT NSString * const cdXMLCalendarServerUpdated = @"updated";
CALDAV_EXPORT NSString * const cdXMLCalendarServerUpdatedBy = @"updated-by";
CALDAV_EXPORT NSString * const cdXMLCalendarServerUser = @"user";
CALDAV_EXPORT NSString * const cdXMLCalendarServerWriteProxyFor = @"calendar-proxy-write-for";
CALDAV_EXPORT NSString * const cdXMLCalendarUserSearchReport = @"calendarserver-principal-search";
CALDAV_EXPORT NSString * const cdXMLCalendarUserType = @"calendar-user-type";
CALDAV_EXPORT NSString * const cdXMLContext = @"context";
CALDAV_EXPORT NSString * const cdXMLFirstName = @"first-name";
CALDAV_EXPORT NSString * const cdXMLLanguageCode = @"language-code";
CALDAV_EXPORT NSString * const cdXMLLastName = @"last-name";
CALDAV_EXPORT NSString * const cdXMLLocationCode = @"location-code";
CALDAV_EXPORT NSString * const cdXMLRecordType = @"record-type";
CALDAV_EXPORT NSString * const cdXMLSearchToken = @"search-token";
CALDAV_EXPORT NSString * const cdXMLSupportedCalendarComponentSets = @"supported-calendar-component-sets";
CALDAV_EXPORT NSString * const cdXMLTimedEventDefaultAlarm = @"default-alarm-vevent-datetime";
CALDAV_EXPORT NSString * const kCalDAVDoesNotSupportCalendarCreation = @"kCalDAVDoesNotSupportCalendarCreation";
CALDAV_EXPORT NSString * const kCalDAVServerTypeKey = @"CalDAVServerType";
CALDAV_EXPORT NSString * const kCalDAVServerVersionKey = @"CalDAVServerVersion";
CALDAV_EXPORT NSString * const kCalendarServerType = @"CalendarServer";
CALDAV_EXPORT NSString * const kGoogleCalDAVServerType = @"Google";
CALDAV_EXPORT NSString * const kMobileMeCalDAVServerType = @"MobileMe";
CALDAV_EXPORT NSString * const kOracleBeehiveCalDAVServerType = @"Oracle Beehive";
CALDAV_EXPORT NSString * const kUnknownCalDAVServerType = @"Unknown";
CALDAV_EXPORT NSString * const kYahooCalDAVServerType = @"Yahoo";
CALDAV_EXPORT NSString * const kiCloudCalDAVServerType = @"iCloud";

/* GUESS: data by the page the probe saw or by the name (see PROVENANCE.md); type and value. */
CALDAV_EXPORT const void *kUnknownCalDAVServerVersion = NULL;

static inline void CalDAVForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define CALDAV_FWD_CLASS(Cls) \
	CALDAV_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { CalDAVForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { CalDAVForwardInvocation(self, inv); } \
	@end

CALDAV_FWD_CLASS(CalDAVCalendarUserAddress)
CALDAV_FWD_CLASS(CalDAVCalendarUserAddressItemTranslator)
CALDAV_FWD_CLASS(CalDAVOccurrenceChange)
CALDAV_FWD_CLASS(CalDAVPrincipalEmailDetailsResult)
CALDAV_FWD_CLASS(CalDAVPrincipalSearchPropertySet)
CALDAV_FWD_CLASS(CalDAVPrincipalSearchSupport)
CALDAV_FWD_CLASS(CalDAVRecurrenceSplitAction)
CALDAV_FWD_CLASS(CalDAVReportJunkAction)
CALDAV_FWD_CLASS(CalDAVScheduleChangesProperty)
CALDAV_FWD_CLASS(CalDAVServerVersion)
CALDAV_FWD_CLASS(CalDAVUtils)
CALDAV_FWD_CLASS(CalDAVAddDropBoxAttachmentsTaskGroup)
CALDAV_FWD_CLASS(CalDAVAddManagedAttachmentsTaskGroup)
CALDAV_FWD_CLASS(CalDAVBulkUploadTaskGroup)
CALDAV_FWD_CLASS(CalDAVCalendarColorItem)
CALDAV_FWD_CLASS(CalDAVCalendarInfoSyncTaskGroup)
CALDAV_FWD_CLASS(CalDAVCalendarInfoTaskGroup)
CALDAV_FWD_CLASS(CalDAVCalendarItemData)
CALDAV_FWD_CLASS(CalDAVCalendarQueryTask)
CALDAV_FWD_CLASS(CalDAVCalendarSearchTask)
CALDAV_FWD_CLASS(CalDAVCalendarServerAccessItem)
CALDAV_FWD_CLASS(CalDAVCalendarServerActionItem)
CALDAV_FWD_CLASS(CalDAVCalendarServerAllowedSharingModesItem)
CALDAV_FWD_CLASS(CalDAVCalendarServerChangedParameterItem)
CALDAV_FWD_CLASS(CalDAVCalendarServerChangedPropertyItem)
CALDAV_FWD_CLASS(CalDAVCalendarServerChangesItem)
CALDAV_FWD_CLASS(CalDAVCalendarServerDeletedDetailsItem)
CALDAV_FWD_CLASS(CalDAVCalendarServerInviteItem)
CALDAV_FWD_CLASS(CalDAVCalendarServerInviteNotificationItem)
CALDAV_FWD_CLASS(CalDAVCalendarServerInviteReplyItem)
CALDAV_FWD_CLASS(CalDAVCalendarServerNotificationItem)
CALDAV_FWD_CLASS(CalDAVCalendarServerNotificationTypeItem)
CALDAV_FWD_CLASS(CalDAVCalendarServerOrganizerItem)
CALDAV_FWD_CLASS(CalDAVCalendarServerRecurrenceItem)
CALDAV_FWD_CLASS(CalDAVCalendarServerResourceChangeElement)
CALDAV_FWD_CLASS(CalDAVCalendarServerResourceChangedItem)
CALDAV_FWD_CLASS(CalDAVCalendarServerScheduleChangesItem)
CALDAV_FWD_CLASS(CalDAVCalendarServerUserItem)
CALDAV_FWD_CLASS(CalDAVCalendarUserSearchTask)
CALDAV_FWD_CLASS(CalDAVChecksumVersionsItem)
CALDAV_FWD_CLASS(CalDAVCompItem)
CALDAV_FWD_CLASS(CalDAVConcreteServerVersion)
CALDAV_FWD_CLASS(CalDAVContainer)
CALDAV_FWD_CLASS(CalDAVContainerMultiGetTask)
CALDAV_FWD_CLASS(CalDAVContainerSyncTaskGroup)
CALDAV_FWD_CLASS(CalDAVDeleteCalendarItemTask)
CALDAV_FWD_CLASS(CalDAVGetAccountPropertiesTaskGroup)
CALDAV_FWD_CLASS(CalDAVGetCalendarItemTask)
CALDAV_FWD_CLASS(CalDAVGetDelegatesBaseTaskGroup)
CALDAV_FWD_CLASS(CalDAVGetNotificationItemTask)
CALDAV_FWD_CLASS(CalDAVGetOfficeHoursTaskGroup)
CALDAV_FWD_CLASS(CalDAVGetPrincipalEmailDetailsTaskGroup)
CALDAV_FWD_CLASS(CalDAVItemWithRecurrenceChildren)
CALDAV_FWD_CLASS(CalDAVMergeUploadTaskGroup)
CALDAV_FWD_CLASS(CalDAVMkcalendarResponseItem)
CALDAV_FWD_CLASS(CalDAVMkcalendarTask)
CALDAV_FWD_CLASS(CalDAVMkcalendarWithFallbackTaskGroup)
CALDAV_FWD_CLASS(CalDAVModifyCalendarSharingLevelTaskGroup)
CALDAV_FWD_CLASS(CalDAVModifySharedCalendarShareeListPostTask)
CALDAV_FWD_CLASS(CalDAVModifySharedCalendarShareeListTaskGroup)
CALDAV_FWD_CLASS(CalDAVMultiMoveWithFallbackTaskGroup)
CALDAV_FWD_CLASS(CalDAVMultiPutTask)
CALDAV_FWD_CLASS(CalDAVNotificationContainerSyncTaskGroup)
CALDAV_FWD_CLASS(CalDAVNotificationItemData)
CALDAV_FWD_CLASS(CalDAVOperation)
CALDAV_FWD_CLASS(CalDAVPostAuditFailureTask)
CALDAV_FWD_CLASS(CalDAVPostCalendarItemRecurrenceSplitTask)
CALDAV_FWD_CLASS(CalDAVPostCalendarItemTask)
CALDAV_FWD_CLASS(CalDAVPostStreamTask)
CALDAV_FWD_CLASS(CalDAVPostWithSharedAsResponse)
CALDAV_FWD_CLASS(CalDAVPrincipalPropertySearchTask)
CALDAV_FWD_CLASS(CalDAVPropPatchWithFallbackTaskGroup)
CALDAV_FWD_CLASS(CalDAVPutCalendarItemTask)
CALDAV_FWD_CLASS(CalDAVRecurrenceSplitTaskGroup)
CALDAV_FWD_CLASS(CalDAVReplyToSharedCalendarInvitationTaskGroup)
CALDAV_FWD_CLASS(CalDAVReportJunkTaskGroup)
CALDAV_FWD_CLASS(CalDAVResourceTypeItem)
CALDAV_FWD_CLASS(CalDAVRetrieveSharedCalendarShareesTaskGroup)
CALDAV_FWD_CLASS(CalDAVScheduleCalendarTranspItem)
CALDAV_FWD_CLASS(CalDAVScheduleResponseDetailsItem)
CALDAV_FWD_CLASS(CalDAVScheduleResponseItem)
CALDAV_FWD_CLASS(CalDAVScheduleTask)
CALDAV_FWD_CLASS(CalDAVSetOfficeHoursTaskGroup)
CALDAV_FWD_CLASS(CalDAVSupportedCalendarComponentSet)
CALDAV_FWD_CLASS(CalDAVSupportedCalendarComponentSets)
CALDAV_FWD_CLASS(CalDAVUpdateFreeBusySetTaskGroup)
CALDAV_FWD_CLASS(CalDAVUpdateGrantedDelegatesTaskGroup)
CALDAV_FWD_CLASS(CalDAVUpdateOwnerItem)
CALDAV_FWD_CLASS(CalDAVAccountPropertyRefreshOperation)
CALDAV_FWD_CLASS(CalDAVCalendarPropertyRefreshOperation)
CALDAV_FWD_CLASS(CalDAVCalendarServerCancelItem)
CALDAV_FWD_CLASS(CalDAVCalendarServerCollectionChangesElement)
CALDAV_FWD_CLASS(CalDAVCalendarServerCollectionUpdatesElement)
CALDAV_FWD_CLASS(CalDAVCalendarServerReplyItem)
CALDAV_FWD_CLASS(CalDAVCalendarServerResourceChangeDeletedElement)
CALDAV_FWD_CLASS(CalDAVCalendarServerResourceChangeUpdatedElement)
CALDAV_FWD_CLASS(CalDAVCalendarServerUpdateItem)
CALDAV_FWD_CLASS(CalDAVCalendarSyncOperation)
CALDAV_FWD_CLASS(CalDAVContainerChecksumSyncTaskGroup)
CALDAV_FWD_CLASS(CalDAVFreeBusyLookupTask)
CALDAV_FWD_CLASS(CalDAVGetDelegatesTaskGroup)
CALDAV_FWD_CLASS(CalDAVGetGrantedDelegatesTaskGroup)
CALDAV_FWD_CLASS(CalendarServerVersion)
CALDAV_FWD_CLASS(GoogleCalDAVServerVersion)
CALDAV_FWD_CLASS(MobileMeCalDAVServerVersion)
CALDAV_FWD_CLASS(OracleBeehiveCalDAVServerVersion)
CALDAV_FWD_CLASS(YahooCalDAVServerVersion)
CALDAV_FWD_CLASS(iCloudCalDAVServerVersion)

#undef CALDAV_FWD_CLASS
