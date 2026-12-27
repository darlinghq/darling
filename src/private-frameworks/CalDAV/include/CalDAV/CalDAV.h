/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef CALDAV_H
#define CALDAV_H

#import <Foundation/Foundation.h>
#import <CoreDAV/CoreDAV.h>

#ifndef CALDAV_EXPORT
#define CALDAV_EXPORT __attribute__((visibility("default")))
#endif

CALDAV_EXPORT @interface CalDAVCalendarUserAddress : NSObject @end
CALDAV_EXPORT @interface CalDAVCalendarUserAddressItemTranslator : NSObject @end
CALDAV_EXPORT @interface CalDAVServerVersion : NSObject @end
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
CALDAV_EXPORT @interface CalDAVItemWithRecurrenceChildren : CoreDAVItem @end
CALDAV_EXPORT @interface CalDAVOperation : CoreDAVTaskGroup @end
CALDAV_EXPORT @interface CalDAVScheduleTask : CoreDAVPostTask @end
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

#endif
