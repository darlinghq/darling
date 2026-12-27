/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef COREDAV_H
#define COREDAV_H

#import <Foundation/Foundation.h>

#ifndef COREDAV_EXPORT
#define COREDAV_EXPORT __attribute__((visibility("default")))
#endif

COREDAV_EXPORT @interface CoreDAVAction : NSObject @end
COREDAV_EXPORT @interface CoreDAVContainer : NSObject @end
COREDAV_EXPORT @interface CoreDAVDiscoveryAccountInfo : NSObject @end
COREDAV_EXPORT @interface CoreDAVExpandProperty : NSObject @end
COREDAV_EXPORT @interface CoreDAVItem : NSObject @end
COREDAV_EXPORT @interface CoreDAVItemParserMapping : NSObject @end
COREDAV_EXPORT @interface CoreDAVLeafDataPayload : NSObject @end
COREDAV_EXPORT @interface CoreDAVLogging : NSObject @end
COREDAV_EXPORT @interface CoreDAVNullParser : NSObject @end
COREDAV_EXPORT @interface CoreDAVOctetStreamParser : NSObject @end
COREDAV_EXPORT @interface CoreDAVParseRule : NSObject @end
COREDAV_EXPORT @interface CoreDAVRequestLogger : NSObject @end
COREDAV_EXPORT @interface CoreDAVSRVResourceRecord : NSObject @end
COREDAV_EXPORT @interface CoreDAVTask : NSObject @end
COREDAV_EXPORT @interface CoreDAVTaskGroup : NSObject @end
COREDAV_EXPORT @interface CoreDAVURLAuthenticationChallengeProxy : NSObject @end
COREDAV_EXPORT @interface CoreDAVXMLData : NSObject @end
COREDAV_EXPORT @interface CoreDAVXMLData_Impl : NSObject @end
COREDAV_EXPORT @interface CoreDAVXMLElementAttribute : NSObject @end
COREDAV_EXPORT @interface CoreDAVXMLElementGenerator : NSObject @end
COREDAV_EXPORT @interface CardDAVAddressBookContainer : CoreDAVContainer @end
COREDAV_EXPORT @interface CardDAVUpdateMeCardTaskGroup : CoreDAVTaskGroup @end
COREDAV_EXPORT @interface CoreDAVACEItem : CoreDAVItem @end
COREDAV_EXPORT @interface CoreDAVACLItem : CoreDAVItem @end
COREDAV_EXPORT @interface CoreDAVACLTask : CoreDAVTask @end
COREDAV_EXPORT @interface CoreDAVActionBackedTask : CoreDAVTask @end
COREDAV_EXPORT @interface CoreDAVBulkChangeTask : CoreDAVTask @end
COREDAV_EXPORT @interface CoreDAVBulkRequestsItem : CoreDAVItem @end
COREDAV_EXPORT @interface CoreDAVBulkRequestsSetItem : CoreDAVItem @end
COREDAV_EXPORT @interface CoreDAVBulkRequestsSupportedItem : CoreDAVItem @end
COREDAV_EXPORT @interface CoreDAVBulkUploadTaskGroup : CoreDAVTaskGroup @end
COREDAV_EXPORT @interface CoreDAVCalendarServerEmailAddressSetItem : CoreDAVItem @end
COREDAV_EXPORT @interface CoreDAVCalendarServerPushTransportsItem : CoreDAVItem @end
COREDAV_EXPORT @interface CoreDAVCalendarServerTransportItem : CoreDAVItem @end
COREDAV_EXPORT @interface CoreDAVContainerInfoSyncTaskGroup : CoreDAVTaskGroup @end
COREDAV_EXPORT @interface CoreDAVContainerInfoTaskGroup : CoreDAVTaskGroup @end
COREDAV_EXPORT @interface CoreDAVContainerMultiGetTask : CoreDAVTask @end
COREDAV_EXPORT @interface CoreDAVContainerQueryTask : CoreDAVTask @end
COREDAV_EXPORT @interface CoreDAVContainerSyncTaskGroup : CoreDAVTaskGroup @end
COREDAV_EXPORT @interface CoreDAVCopyOrMoveTask : CoreDAVTask @end
COREDAV_EXPORT @interface CoreDAVCurrentUserPrincipalItem : CoreDAVItem @end
COREDAV_EXPORT @interface CoreDAVCurrentUserPrivilegeSetItem : CoreDAVItem @end
COREDAV_EXPORT @interface CoreDAVDenyItem : CoreDAVItem @end
COREDAV_EXPORT @interface CoreDAVDiscoveryTaskGroup : CoreDAVTaskGroup @end
COREDAV_EXPORT @interface CoreDAVErrorItem : CoreDAVItem @end
COREDAV_EXPORT @interface CoreDAVGetAccountPropertiesTaskGroup : CoreDAVTaskGroup @end
COREDAV_EXPORT @interface CoreDAVGetTask : CoreDAVTask @end
COREDAV_EXPORT @interface CoreDAVGrantItem : CoreDAVItem @end
COREDAV_EXPORT @interface CoreDAVHeadTask : CoreDAVTask @end
COREDAV_EXPORT @interface CoreDAVICloudQuotaItem : CoreDAVItem @end
COREDAV_EXPORT @interface CoreDAVInvertItem : CoreDAVItem @end
COREDAV_EXPORT @interface CoreDAVItemWithHrefChildItem : CoreDAVItem @end
COREDAV_EXPORT @interface CoreDAVItemWithHrefChildren : CoreDAVItem @end
COREDAV_EXPORT @interface CoreDAVItemWithNoChildren : CoreDAVItem @end
COREDAV_EXPORT @interface CoreDAVLeafItem : CoreDAVItem @end
COREDAV_EXPORT @interface CoreDAVMatchResultsItem : CoreDAVItem @end
COREDAV_EXPORT @interface CoreDAVMkcolResponseItem : CoreDAVItem @end
COREDAV_EXPORT @interface CoreDAVMoveWithFallbackTaskGroup : CoreDAVTaskGroup @end
COREDAV_EXPORT @interface CoreDAVMultiGetWithFallbackTaskGroup : CoreDAVTaskGroup @end
COREDAV_EXPORT @interface CoreDAVMultiMoveWithFallbackTaskGroup : CoreDAVTaskGroup @end
COREDAV_EXPORT @interface CoreDAVMultiPutTask : CoreDAVTask @end
COREDAV_EXPORT @interface CoreDAVMultiStatusItem : CoreDAVItem @end
COREDAV_EXPORT @interface CoreDAVOctetStreamToFileParser : CoreDAVOctetStreamParser @end
COREDAV_EXPORT @interface CoreDAVOptionsTask : CoreDAVTask @end
COREDAV_EXPORT @interface CoreDAVOrderedAction : CoreDAVAction @end
COREDAV_EXPORT @interface CoreDAVPrincipalItem : CoreDAVItem @end
COREDAV_EXPORT @interface CoreDAVPrincipalSearchPropertyItem : CoreDAVItem @end
COREDAV_EXPORT @interface CoreDAVPrincipalSearchPropertySetItem : CoreDAVItem @end
COREDAV_EXPORT @interface CoreDAVPrincipalSearchPropertySetTask : CoreDAVTask @end
COREDAV_EXPORT @interface CoreDAVPropFindItem : CoreDAVItem @end
COREDAV_EXPORT @interface CoreDAVPropStatItem : CoreDAVItem @end
COREDAV_EXPORT @interface CoreDAVPropertyFindBaseTask : CoreDAVTask @end
COREDAV_EXPORT @interface CoreDAVPropertySearchItem : CoreDAVItem @end
COREDAV_EXPORT @interface CoreDAVPropertyUpdateItem : CoreDAVItem @end
COREDAV_EXPORT @interface CoreDAVRecursiveContainerSyncTaskGroup : CoreDAVTaskGroup @end
COREDAV_EXPORT @interface CoreDAVRemoveItem : CoreDAVItem @end
COREDAV_EXPORT @interface CoreDAVResourceTypeItem : CoreDAVItem @end
COREDAV_EXPORT @interface CoreDAVResponseItem : CoreDAVItem @end
COREDAV_EXPORT @interface CoreDAVSRVLookupTask : CoreDAVTask @end
COREDAV_EXPORT @interface CoreDAVSetItem : CoreDAVItem @end
COREDAV_EXPORT @interface CoreDAVSupportedReportItem : CoreDAVItem @end
COREDAV_EXPORT @interface CoreDAVSupportedReportSetItem : CoreDAVItem @end
COREDAV_EXPORT @interface CoreDAVUpdateACLTaskGroup : CoreDAVTaskGroup @end
COREDAV_EXPORT @interface CoreDAVValidatePrincipalsTaskGroup : CoreDAVTaskGroup @end
COREDAV_EXPORT @interface CoreDAVXMLParser : NSXMLParser @end
COREDAV_EXPORT @interface CardDAVBulkChangeTask : CoreDAVBulkChangeTask @end
COREDAV_EXPORT @interface CardDAVBulkUploadTaskGroup : CoreDAVBulkUploadTaskGroup @end
COREDAV_EXPORT @interface CardDAVFolderGetTask : CoreDAVGetTask @end
COREDAV_EXPORT @interface CardDAVFolderInfoTaskGroup : CoreDAVContainerInfoTaskGroup @end
COREDAV_EXPORT @interface CardDAVFolderMultiGetTask : CoreDAVContainerMultiGetTask @end
COREDAV_EXPORT @interface CardDAVFolderQueryTask : CoreDAVContainerQueryTask @end
COREDAV_EXPORT @interface CardDAVFolderSyncTaskGroup : CoreDAVContainerSyncTaskGroup @end
COREDAV_EXPORT @interface CardDAVGetAccountPropertiesTaskGroup : CoreDAVGetAccountPropertiesTaskGroup @end
COREDAV_EXPORT @interface CardDAVMultiPutTask : CoreDAVMultiPutTask @end
COREDAV_EXPORT @interface CoreDAVCopyTask : CoreDAVCopyOrMoveTask @end
COREDAV_EXPORT @interface CoreDAVDeleteTask : CoreDAVActionBackedTask @end
COREDAV_EXPORT @interface CoreDAVExpandPropertiesTask : CoreDAVPropertyFindBaseTask @end
COREDAV_EXPORT @interface CoreDAVFolderContentsMultiGetTask : CoreDAVContainerMultiGetTask @end
COREDAV_EXPORT @interface CoreDAVGetToFileTask : CoreDAVGetTask @end
COREDAV_EXPORT @interface CoreDAVHrefItem : CoreDAVLeafItem @end
COREDAV_EXPORT @interface CoreDAVItemWithHrefChildItemTolerateBarePayload : CoreDAVItemWithHrefChildItem @end
COREDAV_EXPORT @interface CoreDAVMkcolTask : CoreDAVActionBackedTask @end
COREDAV_EXPORT @interface CoreDAVMoveTask : CoreDAVCopyOrMoveTask @end
COREDAV_EXPORT @interface CoreDAVPostOrPutTask : CoreDAVActionBackedTask @end
COREDAV_EXPORT @interface CoreDAVPrincipalPropertySearchTask : CoreDAVPropertyFindBaseTask @end
COREDAV_EXPORT @interface CoreDAVPropFindTask : CoreDAVPropertyFindBaseTask @end
COREDAV_EXPORT @interface CoreDAVPropPatchTask : CoreDAVActionBackedTask @end
COREDAV_EXPORT @interface CoreDAVSyncReportItem : CoreDAVMultiStatusItem @end
COREDAV_EXPORT @interface CoreDAVSyncReportTask : CoreDAVPropertyFindBaseTask @end
COREDAV_EXPORT @interface CoreDAVPostTask : CoreDAVPostOrPutTask @end
COREDAV_EXPORT @interface CoreDAVPutTask : CoreDAVPostOrPutTask @end
COREDAV_EXPORT @interface CoreDAVPutStreamTask : CoreDAVPutTask @end

#endif
