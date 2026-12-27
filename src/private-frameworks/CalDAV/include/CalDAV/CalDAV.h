/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef CALDAV_H
#define CALDAV_H

#import <Foundation/Foundation.h>
#import <CoreDAV/CoreDAV.h>

#ifndef CALDAV_EXPORT
#define CALDAV_EXPORT __attribute__((visibility("default")))
#endif

CALDAV_EXPORT extern NSString * const CalDAVComplianceClass_AutoSchedule;
CALDAV_EXPORT extern NSString * const CalDAVComplianceClass_CalendarAudit;
CALDAV_EXPORT extern NSString * const CalDAVComplianceClass_CalendarAvailability;
CALDAV_EXPORT extern NSString * const CalDAVComplianceClass_CalendarHomeSync;
CALDAV_EXPORT extern NSString * const CalDAVComplianceClass_CalendarManagedAttachments;
CALDAV_EXPORT extern NSString * const CalDAVComplianceClass_CalendarNoTimezone;
CALDAV_EXPORT extern NSString * const CalDAVComplianceClass_CalendarQueryExtended;
CALDAV_EXPORT extern NSString * const CalDAVComplianceClass_CalendarRecurrenceSplit;
CALDAV_EXPORT extern NSString * const CalDAVComplianceClass_CalendarRole;
CALDAV_EXPORT extern NSString * const CalDAVComplianceClass_ClearingPrivateComments;
CALDAV_EXPORT extern NSString * const CalDAVComplianceClass_DefaultAlarms;
CALDAV_EXPORT extern NSString * const CalDAVComplianceClass_InboxAvailability;
CALDAV_EXPORT extern NSString * const CalDAVComplianceClass_LikenessPropagation;
CALDAV_EXPORT extern NSString * const CalDAVComplianceClass_ManagedSubscriptionCalendars;
CALDAV_EXPORT extern NSString * const CalDAVComplianceClass_PrincipalPropertySearch;
CALDAV_EXPORT extern NSString * const CalDAVComplianceClass_PrivateComments;
CALDAV_EXPORT extern NSString * const CalDAVComplianceClass_PrivateEvents;
CALDAV_EXPORT extern NSString * const CalDAVComplianceClass_Proxy;
CALDAV_EXPORT extern NSString * const CalDAVComplianceClass_Sharing;
CALDAV_EXPORT extern NSString * const CalDAVComplianceClass_SharingNoScheduling;
CALDAV_EXPORT extern NSString * const CalDAVComplianceClass_SubscriptionCalendars;
CALDAV_EXPORT extern NSString * const CalDAVComplianceClass_SubscriptionMirroring;
CALDAV_EXPORT extern NSString * const CalDAVComplianceClass_Telephone;
CALDAV_EXPORT extern NSString * const CalDAVErrorDomain;
CALDAV_EXPORT extern NSString * const CalDAVHTTPHeader_IfScheduleTagMatch;
CALDAV_EXPORT extern NSString * const CalDAVHTTPHeader_ScheduleReply;
CALDAV_EXPORT extern NSString * const CalDAVHTTPHeader_ScheduleTag;
CALDAV_EXPORT extern NSString * const CalDAVPrincipalRecordType_Groups;
CALDAV_EXPORT extern NSString * const CalDAVPrincipalRecordType_Locations;
CALDAV_EXPORT extern NSString * const CalDAVPrincipalRecordType_Resources;
CALDAV_EXPORT extern NSString * const CalDAVPrincipalRecordType_Users;
CALDAV_EXPORT extern NSString * const CalDAVPrincipalResultType_Group;
CALDAV_EXPORT extern NSString * const CalDAVPrincipalResultType_Person;
CALDAV_EXPORT extern NSString * const CalDAVPrincipalResultType_Resource;
CALDAV_EXPORT extern NSString * const CalDAVPrincipalResultType_Room;
CALDAV_EXPORT extern NSString * const CalDAVPrincipalResultType_Unknown;
CALDAV_EXPORT extern NSString * const CalDAVRemoveShareeItemKey;
CALDAV_EXPORT extern NSString * const CalDAVRemoveShareeMuteKey;
CALDAV_EXPORT extern NSString * const DAVHTTPSScheme;
CALDAV_EXPORT extern NSString * const DAVHTTPScheme;

CALDAV_EXPORT @interface CalDAVCalendarUserAddress : NSObject @end
CALDAV_EXPORT @interface CalDAVCalendarUserAddressItemTranslator : NSObject @end
CALDAV_EXPORT @interface CalDAVOccurrenceChange : NSObject @end
CALDAV_EXPORT @interface CalDAVPrincipalEmailDetailsResult : NSObject @end
CALDAV_EXPORT @interface CalDAVPrincipalSearchPropertySet : NSObject @end
CALDAV_EXPORT @interface CalDAVPrincipalSearchSupport : NSObject @end
CALDAV_EXPORT @interface CalDAVRecurrenceSplitAction : NSObject @end
CALDAV_EXPORT @interface CalDAVReportJunkAction : NSObject @end
CALDAV_EXPORT @interface CalDAVScheduleChangesProperty : NSObject @end
CALDAV_EXPORT @interface CalDAVServerVersion : NSObject @end
CALDAV_EXPORT @interface CalDAVUtils : NSObject @end
CALDAV_EXPORT @interface CalDAVAddDropBoxAttachmentsTaskGroup : CoreDAVTaskGroup @end
CALDAV_EXPORT @interface CalDAVAddManagedAttachmentsTaskGroup : CoreDAVTaskGroup @end
CALDAV_EXPORT @interface CalDAVBulkUploadTaskGroup : CoreDAVBulkUploadTaskGroup @end
CALDAV_EXPORT @interface CalDAVCalendarColorItem : CoreDAVItem @end
CALDAV_EXPORT @interface CalDAVCalendarInfoSyncTaskGroup : CoreDAVContainerInfoSyncTaskGroup @end
CALDAV_EXPORT @interface CalDAVCalendarInfoTaskGroup : CoreDAVContainerInfoTaskGroup @end
CALDAV_EXPORT @interface CalDAVCalendarItemData : CoreDAVLeafDataPayload @end
CALDAV_EXPORT @interface CalDAVCalendarQueryTask : CoreDAVPropFindTask @end
CALDAV_EXPORT @interface CalDAVCalendarSearchTask : CoreDAVTask @end
CALDAV_EXPORT @interface CalDAVCalendarServerAccessItem : CoreDAVItem @end
CALDAV_EXPORT @interface CalDAVCalendarServerActionItem : CoreDAVItem @end
CALDAV_EXPORT @interface CalDAVCalendarServerAllowedSharingModesItem : CoreDAVItem @end
CALDAV_EXPORT @interface CalDAVCalendarServerChangedParameterItem : CoreDAVItemWithNoChildren @end
CALDAV_EXPORT @interface CalDAVCalendarServerChangedPropertyItem : CoreDAVItem @end
CALDAV_EXPORT @interface CalDAVCalendarServerChangesItem : CoreDAVItem @end
CALDAV_EXPORT @interface CalDAVCalendarServerDeletedDetailsItem : CoreDAVItem @end
CALDAV_EXPORT @interface CalDAVCalendarServerInviteItem : CoreDAVItem @end
CALDAV_EXPORT @interface CalDAVCalendarServerInviteNotificationItem : CoreDAVItem @end
CALDAV_EXPORT @interface CalDAVCalendarServerInviteReplyItem : CoreDAVItem @end
CALDAV_EXPORT @interface CalDAVCalendarServerNotificationItem : CoreDAVItem @end
CALDAV_EXPORT @interface CalDAVCalendarServerNotificationTypeItem : CoreDAVItem @end
CALDAV_EXPORT @interface CalDAVCalendarServerOrganizerItem : CoreDAVItem @end
CALDAV_EXPORT @interface CalDAVCalendarServerRecurrenceItem : CoreDAVItem @end
CALDAV_EXPORT @interface CalDAVCalendarServerResourceChangeElement : CoreDAVItemWithHrefChildItem @end
CALDAV_EXPORT @interface CalDAVCalendarServerResourceChangedItem : CoreDAVItem @end
CALDAV_EXPORT @interface CalDAVCalendarServerScheduleChangesItem : CoreDAVItem @end
CALDAV_EXPORT @interface CalDAVCalendarServerUserItem : CoreDAVItem @end
CALDAV_EXPORT @interface CalDAVCalendarUserSearchTask : CoreDAVPropertyFindBaseTask @end
CALDAV_EXPORT @interface CalDAVChecksumVersionsItem : CoreDAVItem @end
CALDAV_EXPORT @interface CalDAVCompItem : CoreDAVItem @end
CALDAV_EXPORT @interface CalDAVConcreteServerVersion : CalDAVServerVersion @end
CALDAV_EXPORT @interface CalDAVContainer : CoreDAVContainer @end
CALDAV_EXPORT @interface CalDAVContainerMultiGetTask : CoreDAVContainerMultiGetTask @end
CALDAV_EXPORT @interface CalDAVContainerSyncTaskGroup : CoreDAVContainerSyncTaskGroup @end
CALDAV_EXPORT @interface CalDAVDeleteCalendarItemTask : CoreDAVDeleteTask @end
CALDAV_EXPORT @interface CalDAVGetAccountPropertiesTaskGroup : CoreDAVGetAccountPropertiesTaskGroup @end
CALDAV_EXPORT @interface CalDAVGetCalendarItemTask : CoreDAVGetTask @end
CALDAV_EXPORT @interface CalDAVGetDelegatesBaseTaskGroup : CoreDAVTaskGroup @end
CALDAV_EXPORT @interface CalDAVGetNotificationItemTask : CoreDAVGetTask @end
CALDAV_EXPORT @interface CalDAVGetOfficeHoursTaskGroup : CoreDAVTaskGroup @end
CALDAV_EXPORT @interface CalDAVGetPrincipalEmailDetailsTaskGroup : CoreDAVTaskGroup @end
CALDAV_EXPORT @interface CalDAVItemWithRecurrenceChildren : CoreDAVItem @end
CALDAV_EXPORT @interface CalDAVMergeUploadTaskGroup : CoreDAVTaskGroup @end
CALDAV_EXPORT @interface CalDAVMkcalendarResponseItem : CoreDAVItem @end
CALDAV_EXPORT @interface CalDAVMkcalendarTask : CoreDAVTask @end
CALDAV_EXPORT @interface CalDAVMkcalendarWithFallbackTaskGroup : CoreDAVTaskGroup @end
CALDAV_EXPORT @interface CalDAVModifyCalendarSharingLevelTaskGroup : CoreDAVTaskGroup @end
CALDAV_EXPORT @interface CalDAVModifySharedCalendarShareeListPostTask : CoreDAVPostTask @end
CALDAV_EXPORT @interface CalDAVModifySharedCalendarShareeListTaskGroup : CoreDAVTaskGroup @end
CALDAV_EXPORT @interface CalDAVMultiMoveWithFallbackTaskGroup : CoreDAVMultiMoveWithFallbackTaskGroup @end
CALDAV_EXPORT @interface CalDAVMultiPutTask : CoreDAVMultiPutTask @end
CALDAV_EXPORT @interface CalDAVNotificationContainerSyncTaskGroup : CoreDAVContainerSyncTaskGroup @end
CALDAV_EXPORT @interface CalDAVNotificationItemData : CoreDAVLeafDataPayload @end
CALDAV_EXPORT @interface CalDAVOperation : CoreDAVTaskGroup @end
CALDAV_EXPORT @interface CalDAVPostAuditFailureTask : CoreDAVPostTask @end
CALDAV_EXPORT @interface CalDAVPostCalendarItemRecurrenceSplitTask : CoreDAVPropertyFindBaseTask @end
CALDAV_EXPORT @interface CalDAVPostCalendarItemTask : CoreDAVPostTask @end
CALDAV_EXPORT @interface CalDAVPostStreamTask : CoreDAVPostTask @end
CALDAV_EXPORT @interface CalDAVPostWithSharedAsResponse : CoreDAVPostTask @end
CALDAV_EXPORT @interface CalDAVPrincipalPropertySearchTask : CoreDAVPrincipalPropertySearchTask @end
CALDAV_EXPORT @interface CalDAVPropPatchWithFallbackTaskGroup : CoreDAVTaskGroup @end
CALDAV_EXPORT @interface CalDAVPutCalendarItemTask : CoreDAVPutTask @end
CALDAV_EXPORT @interface CalDAVRecurrenceSplitTaskGroup : CoreDAVTaskGroup @end
CALDAV_EXPORT @interface CalDAVReplyToSharedCalendarInvitationTaskGroup : CoreDAVTaskGroup @end
CALDAV_EXPORT @interface CalDAVReportJunkTaskGroup : CoreDAVTaskGroup @end
CALDAV_EXPORT @interface CalDAVResourceTypeItem : CoreDAVResourceTypeItem @end
CALDAV_EXPORT @interface CalDAVRetrieveSharedCalendarShareesTaskGroup : CoreDAVTaskGroup @end
CALDAV_EXPORT @interface CalDAVScheduleCalendarTranspItem : CoreDAVItem @end
CALDAV_EXPORT @interface CalDAVScheduleResponseDetailsItem : CoreDAVItem @end
CALDAV_EXPORT @interface CalDAVScheduleResponseItem : CoreDAVItem @end
CALDAV_EXPORT @interface CalDAVScheduleTask : CoreDAVPostTask @end
CALDAV_EXPORT @interface CalDAVSetOfficeHoursTaskGroup : CoreDAVTaskGroup @end
CALDAV_EXPORT @interface CalDAVSupportedCalendarComponentSet : CoreDAVItem @end
CALDAV_EXPORT @interface CalDAVSupportedCalendarComponentSets : CoreDAVItem @end
CALDAV_EXPORT @interface CalDAVUpdateFreeBusySetTaskGroup : CoreDAVTaskGroup @end
CALDAV_EXPORT @interface CalDAVUpdateGrantedDelegatesTaskGroup : CoreDAVTaskGroup @end
CALDAV_EXPORT @interface CalDAVUpdateOwnerItem : CoreDAVItem @end
CALDAV_EXPORT @interface CalDAVAccountPropertyRefreshOperation : CalDAVOperation @end
CALDAV_EXPORT @interface CalDAVCalendarPropertyRefreshOperation : CalDAVOperation @end
CALDAV_EXPORT @interface CalDAVCalendarServerCancelItem : CalDAVItemWithRecurrenceChildren @end
CALDAV_EXPORT @interface CalDAVCalendarServerCollectionChangesElement : CalDAVCalendarServerResourceChangeElement @end
CALDAV_EXPORT @interface CalDAVCalendarServerCollectionUpdatesElement : CalDAVCalendarServerResourceChangeElement @end
CALDAV_EXPORT @interface CalDAVCalendarServerReplyItem : CalDAVItemWithRecurrenceChildren @end
CALDAV_EXPORT @interface CalDAVCalendarServerResourceChangeDeletedElement : CalDAVCalendarServerResourceChangeElement @end
CALDAV_EXPORT @interface CalDAVCalendarServerResourceChangeUpdatedElement : CalDAVCalendarServerResourceChangeElement @end
CALDAV_EXPORT @interface CalDAVCalendarServerUpdateItem : CalDAVItemWithRecurrenceChildren @end
CALDAV_EXPORT @interface CalDAVCalendarSyncOperation : CalDAVOperation @end
CALDAV_EXPORT @interface CalDAVContainerChecksumSyncTaskGroup : CalDAVContainerSyncTaskGroup @end
CALDAV_EXPORT @interface CalDAVFreeBusyLookupTask : CalDAVScheduleTask @end
CALDAV_EXPORT @interface CalDAVGetDelegatesTaskGroup : CalDAVGetDelegatesBaseTaskGroup @end
CALDAV_EXPORT @interface CalDAVGetGrantedDelegatesTaskGroup : CalDAVGetDelegatesBaseTaskGroup @end
CALDAV_EXPORT @interface CalendarServerVersion : CalDAVConcreteServerVersion @end
CALDAV_EXPORT @interface GoogleCalDAVServerVersion : CalDAVConcreteServerVersion @end
CALDAV_EXPORT @interface MobileMeCalDAVServerVersion : CalDAVConcreteServerVersion @end
CALDAV_EXPORT @interface OracleBeehiveCalDAVServerVersion : CalDAVConcreteServerVersion @end
CALDAV_EXPORT @interface YahooCalDAVServerVersion : CalDAVConcreteServerVersion @end
CALDAV_EXPORT @interface iCloudCalDAVServerVersion : CalDAVConcreteServerVersion @end

#endif
