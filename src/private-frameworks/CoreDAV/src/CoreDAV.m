/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <CoreDAV/CoreDAV.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "CoreDAV.m must be compiled with MRC (-fno-objc-arc)"
#endif

static inline void CoreDAVForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define COREDAV_FWD_CLASS(Cls) \
	COREDAV_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { CoreDAVForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { CoreDAVForwardInvocation(self, inv); } \
	@end

COREDAV_FWD_CLASS(CoreDAVAction)
COREDAV_FWD_CLASS(CoreDAVContainer)
COREDAV_FWD_CLASS(CoreDAVDiscoveryAccountInfo)
COREDAV_FWD_CLASS(CoreDAVExpandProperty)
COREDAV_FWD_CLASS(CoreDAVItem)
COREDAV_FWD_CLASS(CoreDAVItemParserMapping)
COREDAV_FWD_CLASS(CoreDAVLeafDataPayload)
COREDAV_FWD_CLASS(CoreDAVLogging)
COREDAV_FWD_CLASS(CoreDAVTask)
COREDAV_FWD_CLASS(CoreDAVTaskGroup)
COREDAV_FWD_CLASS(CardDAVAddressBookContainer)
COREDAV_FWD_CLASS(CardDAVUpdateMeCardTaskGroup)
COREDAV_FWD_CLASS(CoreDAVACEItem)
COREDAV_FWD_CLASS(CoreDAVACLItem)
COREDAV_FWD_CLASS(CoreDAVACLTask)
COREDAV_FWD_CLASS(CoreDAVActionBackedTask)
COREDAV_FWD_CLASS(CoreDAVBulkChangeTask)
COREDAV_FWD_CLASS(CoreDAVBulkRequestsItem)
COREDAV_FWD_CLASS(CoreDAVBulkRequestsSetItem)
COREDAV_FWD_CLASS(CoreDAVBulkRequestsSupportedItem)
COREDAV_FWD_CLASS(CoreDAVBulkUploadTaskGroup)
COREDAV_FWD_CLASS(CoreDAVCalendarServerEmailAddressSetItem)
COREDAV_FWD_CLASS(CoreDAVCalendarServerPushTransportsItem)
COREDAV_FWD_CLASS(CoreDAVCalendarServerTransportItem)
COREDAV_FWD_CLASS(CoreDAVContainerInfoSyncTaskGroup)
COREDAV_FWD_CLASS(CoreDAVContainerInfoTaskGroup)
COREDAV_FWD_CLASS(CoreDAVContainerMultiGetTask)
COREDAV_FWD_CLASS(CoreDAVContainerQueryTask)
COREDAV_FWD_CLASS(CoreDAVContainerSyncTaskGroup)
COREDAV_FWD_CLASS(CoreDAVCopyOrMoveTask)
COREDAV_FWD_CLASS(CoreDAVCurrentUserPrincipalItem)
COREDAV_FWD_CLASS(CoreDAVCurrentUserPrivilegeSetItem)
COREDAV_FWD_CLASS(CoreDAVDenyItem)
COREDAV_FWD_CLASS(CoreDAVDiscoveryTaskGroup)
COREDAV_FWD_CLASS(CoreDAVErrorItem)
COREDAV_FWD_CLASS(CoreDAVGetAccountPropertiesTaskGroup)
COREDAV_FWD_CLASS(CoreDAVGetTask)
COREDAV_FWD_CLASS(CoreDAVGrantItem)
COREDAV_FWD_CLASS(CoreDAVHeadTask)
COREDAV_FWD_CLASS(CoreDAVICloudQuotaItem)
COREDAV_FWD_CLASS(CoreDAVInvertItem)
COREDAV_FWD_CLASS(CoreDAVItemWithHrefChildItem)
COREDAV_FWD_CLASS(CoreDAVItemWithHrefChildren)
COREDAV_FWD_CLASS(CoreDAVItemWithNoChildren)
COREDAV_FWD_CLASS(CoreDAVLeafItem)
COREDAV_FWD_CLASS(CoreDAVMatchResultsItem)
COREDAV_FWD_CLASS(CoreDAVMultiPutTask)
COREDAV_FWD_CLASS(CoreDAVPropertyFindBaseTask)
COREDAV_FWD_CLASS(CardDAVBulkChangeTask)
COREDAV_FWD_CLASS(CardDAVBulkUploadTaskGroup)
COREDAV_FWD_CLASS(CardDAVFolderGetTask)
COREDAV_FWD_CLASS(CardDAVFolderInfoTaskGroup)
COREDAV_FWD_CLASS(CardDAVFolderMultiGetTask)
COREDAV_FWD_CLASS(CardDAVFolderQueryTask)
COREDAV_FWD_CLASS(CardDAVFolderSyncTaskGroup)
COREDAV_FWD_CLASS(CardDAVGetAccountPropertiesTaskGroup)
COREDAV_FWD_CLASS(CardDAVMultiPutTask)
COREDAV_FWD_CLASS(CoreDAVCopyTask)
COREDAV_FWD_CLASS(CoreDAVDeleteTask)
COREDAV_FWD_CLASS(CoreDAVExpandPropertiesTask)
COREDAV_FWD_CLASS(CoreDAVFolderContentsMultiGetTask)
COREDAV_FWD_CLASS(CoreDAVGetToFileTask)
COREDAV_FWD_CLASS(CoreDAVHrefItem)
COREDAV_FWD_CLASS(CoreDAVItemWithHrefChildItemTolerateBarePayload)

#undef COREDAV_FWD_CLASS
