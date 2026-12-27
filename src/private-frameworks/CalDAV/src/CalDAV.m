/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <CalDAV/CalDAV.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "CalDAV.m must be compiled with MRC (-fno-objc-arc)"
#endif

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
CALDAV_FWD_CLASS(CalDAVServerVersion)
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
CALDAV_FWD_CLASS(CalDAVItemWithRecurrenceChildren)
CALDAV_FWD_CLASS(CalDAVOperation)
CALDAV_FWD_CLASS(CalDAVScheduleTask)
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

#undef CALDAV_FWD_CLASS
