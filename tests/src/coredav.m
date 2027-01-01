// CFLAGS: -Isrc/private-frameworks/CoreDAV/include -fno-objc-arc -Wall -Wextra -Werror -framework Foundation -F/System/Library/PrivateFrameworks -framework CoreDAV -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* LP64 Darling stub contract test for CoreDAV.framework (MRC). */

#if !defined(__LP64__)
#error "coredav.m is LP64-only"
#endif

#import <Foundation/Foundation.h>
#import <CoreDAV/CoreDAV.h>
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
#error "coredav.m must be compiled with MRC (-fno-objc-arc)"
#endif

static const char *const kTail = "/CoreDAV.framework/Versions/A/CoreDAV";
static const uint32_t kCompatVer = 0x00010000U, kCurVer = 0x00010000U; /* 1.0.0 / 1.0.0 */

static const char *const kExpectedSyms[] = {
	"_CDVAbstractMethod", "_CDVAppleClientInfoString", "_CDVCleanedStringsFromResponseHeaders", "_CDVDefaultUserAgent",
	"_CDVExtractValuesFromRedirectString", "_CDVHTTPStatusCodeAsStatusString", "_CDVHTTPStatusCodeFromStatusLine",
	"_CDVHTTPStatusCodeRepresentsClientError", "_CDVHTTPStatusCodeRepresentsRedirection", "_CDVHTTPStatusCodeRepresentsServerError",
	"_CDVInheritedInitializerUsageDisallowed", "_CDVLog", "_CDVPLog", "_CDVRelativeOrderHeaderString", "_CDVRunLoopModesToPerformDelayedSelectorsIn",
	"_CDVRunLoopModesToPerformDelayedSelectorsInFromRunLoop", "_CDVUnimplemented", "_CalDAVHTTPHeader_XAppleDAVPushToken", "_CoreDAVErrorDomain",
	"_CoreDAVHTTPHeader_Accept", "_CoreDAVHTTPHeader_AcceptCharset", "_CoreDAVHTTPHeader_AcceptEncoding", "_CoreDAVHTTPHeader_AcceptLanguage",
	"_CoreDAVHTTPHeader_AcceptRanges", "_CoreDAVHTTPHeader_Age", "_CoreDAVHTTPHeader_Allow", "_CoreDAVHTTPHeader_AppleClientInfo",
	"_CoreDAVHTTPHeader_Authorization", "_CoreDAVHTTPHeader_Brief", "_CoreDAVHTTPHeader_CacheControl", "_CoreDAVHTTPHeader_Connection",
	"_CoreDAVHTTPHeader_ContentDisposition", "_CoreDAVHTTPHeader_ContentEncoding", "_CoreDAVHTTPHeader_ContentLanguage",
	"_CoreDAVHTTPHeader_ContentLength", "_CoreDAVHTTPHeader_ContentLocation", "_CoreDAVHTTPHeader_ContentMD5", "_CoreDAVHTTPHeader_ContentRange",
	"_CoreDAVHTTPHeader_ContentType", "_CoreDAVHTTPHeader_DAV", "_CoreDAVHTTPHeader_Date", "_CoreDAVHTTPHeader_Depth", "_CoreDAVHTTPHeader_Destination",
	"_CoreDAVHTTPHeader_ETag", "_CoreDAVHTTPHeader_Expect", "_CoreDAVHTTPHeader_Expires", "_CoreDAVHTTPHeader_From", "_CoreDAVHTTPHeader_Host",
	"_CoreDAVHTTPHeader_If", "_CoreDAVHTTPHeader_IfMatch", "_CoreDAVHTTPHeader_IfModifiedSince", "_CoreDAVHTTPHeader_IfNoneMatch",
	"_CoreDAVHTTPHeader_IfRange", "_CoreDAVHTTPHeader_IfUnmodifiedSince", "_CoreDAVHTTPHeader_Label", "_CoreDAVHTTPHeader_LastModified",
	"_CoreDAVHTTPHeader_Location", "_CoreDAVHTTPHeader_LockToken", "_CoreDAVHTTPHeader_MaxForwards", "_CoreDAVHTTPHeader_Overwrite",
	"_CoreDAVHTTPHeader_Position", "_CoreDAVHTTPHeader_Pragma", "_CoreDAVHTTPHeader_Prefer", "_CoreDAVHTTPHeader_ProxyAuthenticate",
	"_CoreDAVHTTPHeader_ProxyAuthorization", "_CoreDAVHTTPHeader_Range", "_CoreDAVHTTPHeader_Referer", "_CoreDAVHTTPHeader_RetryAfter",
	"_CoreDAVHTTPHeader_Server", "_CoreDAVHTTPHeader_TE", "_CoreDAVHTTPHeader_TimeOut", "_CoreDAVHTTPHeader_Trailer",
	"_CoreDAVHTTPHeader_TransferEncoding", "_CoreDAVHTTPHeader_Upgrade", "_CoreDAVHTTPHeader_UserAgent", "_CoreDAVHTTPHeader_Vary",
	"_CoreDAVHTTPHeader_Via", "_CoreDAVHTTPHeader_WWWAuthenticate", "_CoreDAVHTTPHeader_Warning", "_CoreDAVHTTPHeader_XAcceptClientEncoding",
	"_CoreDAVHTTPHeader_XClientToken", "_CoreDAVHTTPHeader_XClientTokenRequest", "_CoreDAVHTTPHeader_XGuardianRestrictedRelaxed",
	"_CoreDAVHTTPHeader_XMobileMeDAVOptions", "_CoreDAVHTTPHeader_XWebLoginRequired", "_CoreDAVHTTPHeaders", "_CoreDAVHTTPStatusErrorDomain",
	"_OBJC_CLASS_$_CardDAVAddressBookContainer", "_OBJC_CLASS_$_CardDAVBulkChangeTask", "_OBJC_CLASS_$_CardDAVBulkUploadTaskGroup",
	"_OBJC_CLASS_$_CardDAVFolderGetTask", "_OBJC_CLASS_$_CardDAVFolderInfoTaskGroup", "_OBJC_CLASS_$_CardDAVFolderMultiGetTask",
	"_OBJC_CLASS_$_CardDAVFolderQueryTask", "_OBJC_CLASS_$_CardDAVFolderSyncTaskGroup", "_OBJC_CLASS_$_CardDAVGetAccountPropertiesTaskGroup",
	"_OBJC_CLASS_$_CardDAVMultiPutTask", "_OBJC_CLASS_$_CardDAVUpdateMeCardTaskGroup", "_OBJC_CLASS_$_CoreDAVACEItem", "_OBJC_CLASS_$_CoreDAVACLItem",
	"_OBJC_CLASS_$_CoreDAVACLTask", "_OBJC_CLASS_$_CoreDAVAction", "_OBJC_CLASS_$_CoreDAVActionBackedTask", "_OBJC_CLASS_$_CoreDAVBulkChangeTask",
	"_OBJC_CLASS_$_CoreDAVBulkRequestsItem", "_OBJC_CLASS_$_CoreDAVBulkRequestsSetItem", "_OBJC_CLASS_$_CoreDAVBulkRequestsSupportedItem",
	"_OBJC_CLASS_$_CoreDAVBulkUploadTaskGroup", "_OBJC_CLASS_$_CoreDAVCalendarServerEmailAddressSetItem",
	"_OBJC_CLASS_$_CoreDAVCalendarServerPushTransportsItem", "_OBJC_CLASS_$_CoreDAVCalendarServerTransportItem", "_OBJC_CLASS_$_CoreDAVContainer",
	"_OBJC_CLASS_$_CoreDAVContainerInfoSyncTaskGroup", "_OBJC_CLASS_$_CoreDAVContainerInfoTaskGroup", "_OBJC_CLASS_$_CoreDAVContainerMultiGetTask",
	"_OBJC_CLASS_$_CoreDAVContainerQueryTask", "_OBJC_CLASS_$_CoreDAVContainerSyncTaskGroup", "_OBJC_CLASS_$_CoreDAVCopyOrMoveTask",
	"_OBJC_CLASS_$_CoreDAVCopyTask", "_OBJC_CLASS_$_CoreDAVCurrentUserPrincipalItem", "_OBJC_CLASS_$_CoreDAVCurrentUserPrivilegeSetItem",
	"_OBJC_CLASS_$_CoreDAVDeleteTask", "_OBJC_CLASS_$_CoreDAVDenyItem", "_OBJC_CLASS_$_CoreDAVDiscoveryAccountInfo",
	"_OBJC_CLASS_$_CoreDAVDiscoveryTaskGroup", "_OBJC_CLASS_$_CoreDAVErrorItem", "_OBJC_CLASS_$_CoreDAVExpandPropertiesTask",
	"_OBJC_CLASS_$_CoreDAVExpandProperty", "_OBJC_CLASS_$_CoreDAVFolderContentsMultiGetTask", "_OBJC_CLASS_$_CoreDAVGetAccountPropertiesTaskGroup",
	"_OBJC_CLASS_$_CoreDAVGetTask", "_OBJC_CLASS_$_CoreDAVGetToFileTask", "_OBJC_CLASS_$_CoreDAVGrantItem", "_OBJC_CLASS_$_CoreDAVHeadTask",
	"_OBJC_CLASS_$_CoreDAVHrefItem", "_OBJC_CLASS_$_CoreDAVICloudQuotaItem", "_OBJC_CLASS_$_CoreDAVInvertItem", "_OBJC_CLASS_$_CoreDAVItem",
	"_OBJC_CLASS_$_CoreDAVItemParserMapping", "_OBJC_CLASS_$_CoreDAVItemWithHrefChildItem",
	"_OBJC_CLASS_$_CoreDAVItemWithHrefChildItemTolerateBarePayload", "_OBJC_CLASS_$_CoreDAVItemWithHrefChildren",
	"_OBJC_CLASS_$_CoreDAVItemWithNoChildren", "_OBJC_CLASS_$_CoreDAVLeafDataPayload", "_OBJC_CLASS_$_CoreDAVLeafItem", "_OBJC_CLASS_$_CoreDAVLogging",
	"_OBJC_CLASS_$_CoreDAVMatchResultsItem", "_OBJC_CLASS_$_CoreDAVMkcolResponseItem", "_OBJC_CLASS_$_CoreDAVMkcolTask", "_OBJC_CLASS_$_CoreDAVMoveTask",
	"_OBJC_CLASS_$_CoreDAVMoveWithFallbackTaskGroup", "_OBJC_CLASS_$_CoreDAVMultiGetWithFallbackTaskGroup",
	"_OBJC_CLASS_$_CoreDAVMultiMoveWithFallbackTaskGroup", "_OBJC_CLASS_$_CoreDAVMultiPutTask", "_OBJC_CLASS_$_CoreDAVMultiStatusItem",
	"_OBJC_CLASS_$_CoreDAVNullParser", "_OBJC_CLASS_$_CoreDAVOctetStreamParser", "_OBJC_CLASS_$_CoreDAVOctetStreamToFileParser",
	"_OBJC_CLASS_$_CoreDAVOptionsTask", "_OBJC_CLASS_$_CoreDAVOrderedAction", "_OBJC_CLASS_$_CoreDAVParseRule", "_OBJC_CLASS_$_CoreDAVPostOrPutTask",
	"_OBJC_CLASS_$_CoreDAVPostTask", "_OBJC_CLASS_$_CoreDAVPrincipalItem", "_OBJC_CLASS_$_CoreDAVPrincipalPropertySearchTask",
	"_OBJC_CLASS_$_CoreDAVPrincipalSearchPropertyItem", "_OBJC_CLASS_$_CoreDAVPrincipalSearchPropertySetItem",
	"_OBJC_CLASS_$_CoreDAVPrincipalSearchPropertySetTask", "_OBJC_CLASS_$_CoreDAVPropFindItem", "_OBJC_CLASS_$_CoreDAVPropFindTask",
	"_OBJC_CLASS_$_CoreDAVPropPatchTask", "_OBJC_CLASS_$_CoreDAVPropStatItem", "_OBJC_CLASS_$_CoreDAVPropertyFindBaseTask",
	"_OBJC_CLASS_$_CoreDAVPropertySearchItem", "_OBJC_CLASS_$_CoreDAVPropertyUpdateItem", "_OBJC_CLASS_$_CoreDAVPutStreamTask",
	"_OBJC_CLASS_$_CoreDAVPutTask", "_OBJC_CLASS_$_CoreDAVRecursiveContainerSyncTaskGroup", "_OBJC_CLASS_$_CoreDAVRemoveItem",
	"_OBJC_CLASS_$_CoreDAVRequestLogger", "_OBJC_CLASS_$_CoreDAVResourceTypeItem", "_OBJC_CLASS_$_CoreDAVResponseItem",
	"_OBJC_CLASS_$_CoreDAVSRVLookupTask", "_OBJC_CLASS_$_CoreDAVSRVResourceRecord", "_OBJC_CLASS_$_CoreDAVSetItem",
	"_OBJC_CLASS_$_CoreDAVSupportedReportItem", "_OBJC_CLASS_$_CoreDAVSupportedReportSetItem", "_OBJC_CLASS_$_CoreDAVSyncReportItem",
	"_OBJC_CLASS_$_CoreDAVSyncReportTask", "_OBJC_CLASS_$_CoreDAVTask", "_OBJC_CLASS_$_CoreDAVTaskGroup",
	"_OBJC_CLASS_$_CoreDAVURLAuthenticationChallengeProxy", "_OBJC_CLASS_$_CoreDAVUpdateACLTaskGroup", "_OBJC_CLASS_$_CoreDAVValidatePrincipalsTaskGroup",
	"_OBJC_CLASS_$_CoreDAVXMLData", "_OBJC_CLASS_$_CoreDAVXMLData_Impl", "_OBJC_CLASS_$_CoreDAVXMLElementAttribute",
	"_OBJC_CLASS_$_CoreDAVXMLElementGenerator", "_OBJC_CLASS_$_CoreDAVXMLParser", "_OBJC_METACLASS_$_CardDAVAddressBookContainer",
	"_OBJC_METACLASS_$_CardDAVBulkChangeTask", "_OBJC_METACLASS_$_CardDAVBulkUploadTaskGroup", "_OBJC_METACLASS_$_CardDAVFolderGetTask",
	"_OBJC_METACLASS_$_CardDAVFolderInfoTaskGroup", "_OBJC_METACLASS_$_CardDAVFolderMultiGetTask", "_OBJC_METACLASS_$_CardDAVFolderQueryTask",
	"_OBJC_METACLASS_$_CardDAVFolderSyncTaskGroup", "_OBJC_METACLASS_$_CardDAVGetAccountPropertiesTaskGroup", "_OBJC_METACLASS_$_CardDAVMultiPutTask",
	"_OBJC_METACLASS_$_CardDAVUpdateMeCardTaskGroup", "_OBJC_METACLASS_$_CoreDAVACEItem", "_OBJC_METACLASS_$_CoreDAVACLItem",
	"_OBJC_METACLASS_$_CoreDAVACLTask", "_OBJC_METACLASS_$_CoreDAVAction", "_OBJC_METACLASS_$_CoreDAVActionBackedTask",
	"_OBJC_METACLASS_$_CoreDAVBulkChangeTask", "_OBJC_METACLASS_$_CoreDAVBulkRequestsItem", "_OBJC_METACLASS_$_CoreDAVBulkRequestsSetItem",
	"_OBJC_METACLASS_$_CoreDAVBulkRequestsSupportedItem", "_OBJC_METACLASS_$_CoreDAVBulkUploadTaskGroup",
	"_OBJC_METACLASS_$_CoreDAVCalendarServerEmailAddressSetItem", "_OBJC_METACLASS_$_CoreDAVCalendarServerPushTransportsItem",
	"_OBJC_METACLASS_$_CoreDAVCalendarServerTransportItem", "_OBJC_METACLASS_$_CoreDAVContainer", "_OBJC_METACLASS_$_CoreDAVContainerInfoSyncTaskGroup",
	"_OBJC_METACLASS_$_CoreDAVContainerInfoTaskGroup", "_OBJC_METACLASS_$_CoreDAVContainerMultiGetTask", "_OBJC_METACLASS_$_CoreDAVContainerQueryTask",
	"_OBJC_METACLASS_$_CoreDAVContainerSyncTaskGroup", "_OBJC_METACLASS_$_CoreDAVCopyOrMoveTask", "_OBJC_METACLASS_$_CoreDAVCopyTask",
	"_OBJC_METACLASS_$_CoreDAVCurrentUserPrincipalItem", "_OBJC_METACLASS_$_CoreDAVCurrentUserPrivilegeSetItem", "_OBJC_METACLASS_$_CoreDAVDeleteTask",
	"_OBJC_METACLASS_$_CoreDAVDenyItem", "_OBJC_METACLASS_$_CoreDAVDiscoveryAccountInfo", "_OBJC_METACLASS_$_CoreDAVDiscoveryTaskGroup",
	"_OBJC_METACLASS_$_CoreDAVErrorItem", "_OBJC_METACLASS_$_CoreDAVExpandPropertiesTask", "_OBJC_METACLASS_$_CoreDAVExpandProperty",
	"_OBJC_METACLASS_$_CoreDAVFolderContentsMultiGetTask", "_OBJC_METACLASS_$_CoreDAVGetAccountPropertiesTaskGroup", "_OBJC_METACLASS_$_CoreDAVGetTask",
	"_OBJC_METACLASS_$_CoreDAVGetToFileTask", "_OBJC_METACLASS_$_CoreDAVGrantItem", "_OBJC_METACLASS_$_CoreDAVHeadTask",
	"_OBJC_METACLASS_$_CoreDAVHrefItem", "_OBJC_METACLASS_$_CoreDAVICloudQuotaItem", "_OBJC_METACLASS_$_CoreDAVInvertItem",
	"_OBJC_METACLASS_$_CoreDAVItem", "_OBJC_METACLASS_$_CoreDAVItemParserMapping", "_OBJC_METACLASS_$_CoreDAVItemWithHrefChildItem",
	"_OBJC_METACLASS_$_CoreDAVItemWithHrefChildItemTolerateBarePayload", "_OBJC_METACLASS_$_CoreDAVItemWithHrefChildren",
	"_OBJC_METACLASS_$_CoreDAVItemWithNoChildren", "_OBJC_METACLASS_$_CoreDAVLeafDataPayload", "_OBJC_METACLASS_$_CoreDAVLeafItem",
	"_OBJC_METACLASS_$_CoreDAVLogging", "_OBJC_METACLASS_$_CoreDAVMatchResultsItem", "_OBJC_METACLASS_$_CoreDAVMkcolResponseItem",
	"_OBJC_METACLASS_$_CoreDAVMkcolTask", "_OBJC_METACLASS_$_CoreDAVMoveTask", "_OBJC_METACLASS_$_CoreDAVMoveWithFallbackTaskGroup",
	"_OBJC_METACLASS_$_CoreDAVMultiGetWithFallbackTaskGroup", "_OBJC_METACLASS_$_CoreDAVMultiMoveWithFallbackTaskGroup",
	"_OBJC_METACLASS_$_CoreDAVMultiPutTask", "_OBJC_METACLASS_$_CoreDAVMultiStatusItem", "_OBJC_METACLASS_$_CoreDAVNullParser",
	"_OBJC_METACLASS_$_CoreDAVOctetStreamParser", "_OBJC_METACLASS_$_CoreDAVOctetStreamToFileParser", "_OBJC_METACLASS_$_CoreDAVOptionsTask",
	"_OBJC_METACLASS_$_CoreDAVOrderedAction", "_OBJC_METACLASS_$_CoreDAVParseRule", "_OBJC_METACLASS_$_CoreDAVPostOrPutTask",
	"_OBJC_METACLASS_$_CoreDAVPostTask", "_OBJC_METACLASS_$_CoreDAVPrincipalItem", "_OBJC_METACLASS_$_CoreDAVPrincipalPropertySearchTask",
	"_OBJC_METACLASS_$_CoreDAVPrincipalSearchPropertyItem", "_OBJC_METACLASS_$_CoreDAVPrincipalSearchPropertySetItem",
	"_OBJC_METACLASS_$_CoreDAVPrincipalSearchPropertySetTask", "_OBJC_METACLASS_$_CoreDAVPropFindItem", "_OBJC_METACLASS_$_CoreDAVPropFindTask",
	"_OBJC_METACLASS_$_CoreDAVPropPatchTask", "_OBJC_METACLASS_$_CoreDAVPropStatItem", "_OBJC_METACLASS_$_CoreDAVPropertyFindBaseTask",
	"_OBJC_METACLASS_$_CoreDAVPropertySearchItem", "_OBJC_METACLASS_$_CoreDAVPropertyUpdateItem", "_OBJC_METACLASS_$_CoreDAVPutStreamTask",
	"_OBJC_METACLASS_$_CoreDAVPutTask", "_OBJC_METACLASS_$_CoreDAVRecursiveContainerSyncTaskGroup", "_OBJC_METACLASS_$_CoreDAVRemoveItem",
	"_OBJC_METACLASS_$_CoreDAVRequestLogger", "_OBJC_METACLASS_$_CoreDAVResourceTypeItem", "_OBJC_METACLASS_$_CoreDAVResponseItem",
	"_OBJC_METACLASS_$_CoreDAVSRVLookupTask", "_OBJC_METACLASS_$_CoreDAVSRVResourceRecord", "_OBJC_METACLASS_$_CoreDAVSetItem",
	"_OBJC_METACLASS_$_CoreDAVSupportedReportItem", "_OBJC_METACLASS_$_CoreDAVSupportedReportSetItem", "_OBJC_METACLASS_$_CoreDAVSyncReportItem",
	"_OBJC_METACLASS_$_CoreDAVSyncReportTask", "_OBJC_METACLASS_$_CoreDAVTask", "_OBJC_METACLASS_$_CoreDAVTaskGroup",
	"_OBJC_METACLASS_$_CoreDAVURLAuthenticationChallengeProxy", "_OBJC_METACLASS_$_CoreDAVUpdateACLTaskGroup",
	"_OBJC_METACLASS_$_CoreDAVValidatePrincipalsTaskGroup", "_OBJC_METACLASS_$_CoreDAVXMLData", "_OBJC_METACLASS_$_CoreDAVXMLData_Impl",
	"_OBJC_METACLASS_$_CoreDAVXMLElementAttribute", "_OBJC_METACLASS_$_CoreDAVXMLElementGenerator", "_OBJC_METACLASS_$_CoreDAVXMLParser",
	"__CoreDAVSecCopyIdentityFromPersist", "__CoreDAVSecDeleteIdentityByPersistentRef", "__CoreDAVSecIdentityCopySSLClientAuthenticationChain",
	"__systemVersionDict", "_cdXMLACE", "_cdXMLACL", "_cdXMLACLPrincipalPropertySet", "_cdXMLAddMember", "_cdXMLAll", "_cdXMLAllProp",
	"_cdXMLAppleBookmarksURI", "_cdXMLAppleExtraAttributes", "_cdXMLApplyToPrincipalCollectionSet", "_cdXMLAuthenticated", "_cdXMLBind",
	"_cdXMLCalDAVAnyOf", "_cdXMLCalDAVCalendarFreeBusyReport", "_cdXMLCalDAVCalendarHomeSet", "_cdXMLCalDAVCalendarMultiGetReport",
	"_cdXMLCalDAVCalendarQueryReport", "_cdXMLCalDAVCalendarSearchReport", "_cdXMLCalDAVInboxURL", "_cdXMLCalDAVLimit", "_cdXMLCalDAVNResults",
	"_cdXMLCalDAVOutboxURL", "_cdXMLCalDAVTest", "_cdXMLCalDAVURI", "_cdXMLCalDAVUserAddressSet", "_cdXMLCalDAVValidSplit", "_cdXMLCalDAVValidTimezone",
	"_cdXMLCalendar", "_cdXMLCalendarColor", "_cdXMLCalendarData", "_cdXMLCalendarDescription", "_cdXMLCalendarFreeBusySet", "_cdXMLCalendarOrder",
	"_cdXMLCalendarServerAPSBundleID", "_cdXMLCalendarServerAllowedSharingModes", "_cdXMLCalendarServerCanBePublished", "_cdXMLCalendarServerCanBeShared",
	"_cdXMLCalendarServerCategory", "_cdXMLCalendarServerCourierServer", "_cdXMLCalendarServerCreatedBy", "_cdXMLCalendarServerDropboxURL",
	"_cdXMLCalendarServerEmailAddress", "_cdXMLCalendarServerEmailAddressSet", "_cdXMLCalendarServerGetCTag", "_cdXMLCalendarServerLanguage",
	"_cdXMLCalendarServerLastModifiedBy", "_cdXMLCalendarServerMatchResults", "_cdXMLCalendarServerNotificationURL", "_cdXMLCalendarServerPhoneNumber",
	"_cdXMLCalendarServerPrivateComments", "_cdXMLCalendarServerPublishURL", "_cdXMLCalendarServerPushKey", "_cdXMLCalendarServerPushTransports",
	"_cdXMLCalendarServerReadFreeBusy", "_cdXMLCalendarServerRefreshInterval", "_cdXMLCalendarServerRegion", "_cdXMLCalendarServerShared",
	"_cdXMLCalendarServerSource", "_cdXMLCalendarServerSubscribedStripAlarms", "_cdXMLCalendarServerSubscribedStripAttachments",
	"_cdXMLCalendarServerSubscribedStripTodos", "_cdXMLCalendarServerSubscriptionURL", "_cdXMLCalendarServerTitle", "_cdXMLCalendarServerTokenURL",
	"_cdXMLCalendarServerTransport", "_cdXMLCalendarServerUID", "_cdXMLCalendarServerURI", "_cdXMLCalendarServerXMPPHeartbeat",
	"_cdXMLCalendarServerXMPPHeartbeatMinutes", "_cdXMLCalendarServerXMPPHeartbeatURI", "_cdXMLCalendarServerXMPPServer", "_cdXMLCalendarServerXMPPURI",
	"_cdXMLCalendarTimeZone", "_cdXMLCardDAVAddressBook", "_cdXMLCardDAVAddressBookDescription", "_cdXMLCardDAVAddressBookHomeSet",
	"_cdXMLCardDAVAddressBookMultiGetReport", "_cdXMLCardDAVAddressBookQueryReport", "_cdXMLCardDAVAddressData", "_cdXMLCardDAVAllOf",
	"_cdXMLCardDAVAnyOf", "_cdXMLCardDAVCollation", "_cdXMLCardDAVContains", "_cdXMLCardDAVDirectory", "_cdXMLCardDAVDirectoryGateway",
	"_cdXMLCardDAVFilter", "_cdXMLCardDAVGuardianRestricted", "_cdXMLCardDAVICloudQuotaAvailable", "_cdXMLCardDAVICloudQuotaUsed", "_cdXMLCardDAVLimit",
	"_cdXMLCardDAVMatchType", "_cdXMLCardDAVMaxImageSize", "_cdXMLCardDAVMaxResourceSize", "_cdXMLCardDAVMeCard", "_cdXMLCardDAVNResults",
	"_cdXMLCardDAVName", "_cdXMLCardDAVOtherBytes", "_cdXMLCardDAVPropFilter", "_cdXMLCardDAVResourceBytes", "_cdXMLCardDAVResourceCount",
	"_cdXMLCardDAVSearchAddressBook", "_cdXMLCardDAVSyncWallpaper", "_cdXMLCardDAVTest", "_cdXMLCardDAVTextMatch", "_cdXMLCardDAVURI",
	"_cdXMLCardDAVUnicodeCasemap", "_cdXMLCardDAVValidAddressData", "_cdXMLCollection", "_cdXMLComp", "_cdXMLCompFilter", "_cdXMLCoreDAVNoUIDConflict",
	"_cdXMLCreationDate", "_cdXMLCurrentUserPrincipal", "_cdXMLCurrentUserPrivilegeSet", "_cdXMLDAVURI", "_cdXMLDeny", "_cdXMLDepth", "_cdXMLDescription",
	"_cdXMLDisplayName", "_cdXMLEncoding", "_cdXMLError", "_cdXMLExclusive", "_cdXMLExpandProperty", "_cdXMLExpandedGroupMemberSet", "_cdXMLFilter",
	"_cdXMLGetContent", "_cdXMLGetContentType", "_cdXMLGetETag", "_cdXMLGetLastModified", "_cdXMLGrant", "_cdXMLGroupMemberSet", "_cdXMLGroupMembership",
	"_cdXMLHREF", "_cdXMLInclude", "_cdXMLInherited", "_cdXMLInvert", "_cdXMLIsFamilyCalendar", "_cdXMLIsMarkedImmutableSharees",
	"_cdXMLIsMarkedUndeletable", "_cdXMLLocation", "_cdXMLMMAPSEnv", "_cdXMLMMPTag", "_cdXMLMMUserState", "_cdXMLMMeBulkCRUD", "_cdXMLMMeBulkDelete",
	"_cdXMLMMeBulkInsert", "_cdXMLMMeBulkMaxResources", "_cdXMLMMeBulkMaxSize", "_cdXMLMMeBulkRequests", "_cdXMLMMeBulkSimple", "_cdXMLMMeBulkSupported",
	"_cdXMLMMeBulkUpdate", "_cdXMLMMeCalURI", "_cdXMLMMeCtagOkay", "_cdXMLMMeDAVURI", "_cdXMLMMeDelete", "_cdXMLMMeIfMatch", "_cdXMLMMeImageError",
	"_cdXMLMMeInvalidImageType", "_cdXMLMMeMaxImageSize", "_cdXMLMMeMultiPut", "_cdXMLMMeResource", "_cdXMLMMeXMPPDAVURL", "_cdXMLMatch",
	"_cdXMLMaxAttendeesPerInstance", "_cdXMLMaxResources", "_cdXMLMkcol", "_cdXMLMkcolResponse", "_cdXMLMultiGet", "_cdXMLMultiStatus", "_cdXMLMute",
	"_cdXMLName", "_cdXMLNameSpace", "_cdXMLNotification", "_cdXMLNumberOfMatchesWithinLimits", "_cdXMLOpaque", "_cdXMLOwner", "_cdXMLParamFilter",
	"_cdXMLPrincipal", "_cdXMLPrincipalCollectionSet", "_cdXMLPrincipalMatch", "_cdXMLPrincipalPropertySearch", "_cdXMLPrincipalSearchProperty",
	"_cdXMLPrincipalSearchPropertySet", "_cdXMLPrincipalURL", "_cdXMLPrivilege", "_cdXMLProp", "_cdXMLPropFilter", "_cdXMLPropFind", "_cdXMLPropName",
	"_cdXMLPropStat", "_cdXMLProperty", "_cdXMLPropertySearch", "_cdXMLPropertyUpdate", "_cdXMLProtected", "_cdXMLQuotaAvailable", "_cdXMLQuotaExceeded",
	"_cdXMLQuotaUsed", "_cdXMLRead", "_cdXMLReadACL", "_cdXMLReadCurrentUserPrivilegeSet", "_cdXMLRefreshRate", "_cdXMLRemove", "_cdXMLReport",
	"_cdXMLResourceID", "_cdXMLResourceType", "_cdXMLResponse", "_cdXMLResponseDescription", "_cdXMLScheduleCalendarTransp",
	"_cdXMLScheduleDefaultCalendarURL", "_cdXMLScheduleInbox", "_cdXMLScheduleOutbox", "_cdXMLSelf", "_cdXMLSet", "_cdXMLStatus", "_cdXMLSubscribed",
	"_cdXMLSupportedCalendarComponentSet", "_cdXMLSupportedReport", "_cdXMLSupportedReportSet", "_cdXMLSyncCollection", "_cdXMLSyncLevel",
	"_cdXMLSyncToken", "_cdXMLTimeRange", "_cdXMLTransparent", "_cdXMLUnauthenticated", "_cdXMLUnbind", "_cdXMLUnlock", "_cdXMLValidSyncToken",
	"_cdXMLVersion", "_cdXMLWrite", "_cdXMLWriteACL", "_cdXMLWriteContent", "_cdXMLWriteProperties", "_cdXMLiCalURI", "_initializeLibXMLParser",
	"_kCDVRedirectReasonKey", "_kCDVRedirectURLKey",
};

static const struct { const char *sym; const char *val; } kExpectedStrings[] = {
	{"CalDAVHTTPHeader_XAppleDAVPushToken", "X-Apple-DAV-Pushtoken"}, {"CoreDAVErrorDomain", "CoreDAVErrorDomain"}, {"CoreDAVHTTPHeader_Accept", "Accept"},
	{"CoreDAVHTTPHeader_AcceptCharset", "Accept-Charset"}, {"CoreDAVHTTPHeader_AcceptEncoding", "Accept-Encoding"},
	{"CoreDAVHTTPHeader_AcceptLanguage", "Accept-Language"}, {"CoreDAVHTTPHeader_AcceptRanges", "Accept-Ranges"}, {"CoreDAVHTTPHeader_Age", "Age"},
	{"CoreDAVHTTPHeader_Allow", "Allow"}, {"CoreDAVHTTPHeader_AppleClientInfo", "X-Apple-Client-Info"},
	{"CoreDAVHTTPHeader_Authorization", "Authorization"}, {"CoreDAVHTTPHeader_Brief", "Brief"}, {"CoreDAVHTTPHeader_CacheControl", "Cache-Control"},
	{"CoreDAVHTTPHeader_Connection", "Connection"}, {"CoreDAVHTTPHeader_ContentDisposition", "Content-Disposition"},
	{"CoreDAVHTTPHeader_ContentEncoding", "Content-Encoding"}, {"CoreDAVHTTPHeader_ContentLanguage", "Content-Language"},
	{"CoreDAVHTTPHeader_ContentLength", "Content-Length"}, {"CoreDAVHTTPHeader_ContentLocation", "Content-Location"},
	{"CoreDAVHTTPHeader_ContentMD5", "Content-MD5"}, {"CoreDAVHTTPHeader_ContentRange", "Content-Range"},
	{"CoreDAVHTTPHeader_ContentType", "Content-Type"}, {"CoreDAVHTTPHeader_DAV", "DAV"}, {"CoreDAVHTTPHeader_Date", "Date"},
	{"CoreDAVHTTPHeader_Depth", "Depth"}, {"CoreDAVHTTPHeader_Destination", "Destination"}, {"CoreDAVHTTPHeader_ETag", "ETag"},
	{"CoreDAVHTTPHeader_Expect", "Expect"}, {"CoreDAVHTTPHeader_Expires", "Expires"}, {"CoreDAVHTTPHeader_From", "From"},
	{"CoreDAVHTTPHeader_Host", "Host"}, {"CoreDAVHTTPHeader_If", "If"}, {"CoreDAVHTTPHeader_IfMatch", "If-Match"},
	{"CoreDAVHTTPHeader_IfModifiedSince", "If-Modified-Since"}, {"CoreDAVHTTPHeader_IfNoneMatch", "If-None-Match"},
	{"CoreDAVHTTPHeader_IfRange", "If-Range"}, {"CoreDAVHTTPHeader_IfUnmodifiedSince", "If-Unmodified-Since"}, {"CoreDAVHTTPHeader_Label", "Label"},
	{"CoreDAVHTTPHeader_LastModified", "Last-Modified"}, {"CoreDAVHTTPHeader_Location", "Location"}, {"CoreDAVHTTPHeader_LockToken", "Lock-Token"},
	{"CoreDAVHTTPHeader_MaxForwards", "Max-Forwards"}, {"CoreDAVHTTPHeader_Overwrite", "Overwrite"}, {"CoreDAVHTTPHeader_Position", "Position"},
	{"CoreDAVHTTPHeader_Pragma", "Pragma"}, {"CoreDAVHTTPHeader_Prefer", "Prefer"}, {"CoreDAVHTTPHeader_ProxyAuthenticate", "Proxy-Authenticate"},
	{"CoreDAVHTTPHeader_ProxyAuthorization", "Proxy-Authorization"}, {"CoreDAVHTTPHeader_Range", "Range"}, {"CoreDAVHTTPHeader_Referer", "Referer"},
	{"CoreDAVHTTPHeader_RetryAfter", "Retry-After"}, {"CoreDAVHTTPHeader_Server", "Server"}, {"CoreDAVHTTPHeader_TE", "TE"},
	{"CoreDAVHTTPHeader_TimeOut", "TimeOut"}, {"CoreDAVHTTPHeader_Trailer", "Trailer"}, {"CoreDAVHTTPHeader_TransferEncoding", "Transfer-Encoding"},
	{"CoreDAVHTTPHeader_Upgrade", "Upgrade"}, {"CoreDAVHTTPHeader_UserAgent", "User-Agent"}, {"CoreDAVHTTPHeader_Vary", "Vary"},
	{"CoreDAVHTTPHeader_Via", "Via"}, {"CoreDAVHTTPHeader_WWWAuthenticate", "WWW-Authenticate"}, {"CoreDAVHTTPHeader_Warning", "Warning"},
	{"CoreDAVHTTPHeader_XAcceptClientEncoding", "X-Accept-Client-Encoding"}, {"CoreDAVHTTPHeader_XClientToken", "X-ClientToken"},
	{"CoreDAVHTTPHeader_XClientTokenRequest", "X-ClientToken-Request"},
	{"CoreDAVHTTPHeader_XGuardianRestrictedRelaxed", "X-mme-guardian-restricted-relaxed"},
	{"CoreDAVHTTPHeader_XMobileMeDAVOptions", "X-MobileMe-DAV-Options"}, {"CoreDAVHTTPHeader_XWebLoginRequired", "X-Web-Login-Required"},
	{"CoreDAVHTTPHeaders", "CoreDAVHTTPHeaders"}, {"CoreDAVHTTPStatusErrorDomain", "CoreDAVHTTPStatusErrorDomain"}, {"cdXMLACE", "ace"},
	{"cdXMLACL", "acl"}, {"cdXMLACLPrincipalPropertySet", "acl-principal-prop-set"}, {"cdXMLAddMember", "add-member"}, {"cdXMLAll", "all"},
	{"cdXMLAllProp", "allprop"}, {"cdXMLAppleBookmarksURI", "urn:apple:bookmarks"}, {"cdXMLAppleExtraAttributes", "extra-attributes"},
	{"cdXMLApplyToPrincipalCollectionSet", "apply-to-principal-collection-set"}, {"cdXMLAuthenticated", "authenticated"}, {"cdXMLBind", "bind"},
	{"cdXMLCalDAVAnyOf", "anyof"}, {"cdXMLCalDAVCalendarFreeBusyReport", "free-busy-query"}, {"cdXMLCalDAVCalendarHomeSet", "calendar-home-set"},
	{"cdXMLCalDAVCalendarMultiGetReport", "calendar-multiget"}, {"cdXMLCalDAVCalendarQueryReport", "calendar-query"},
	{"cdXMLCalDAVCalendarSearchReport", "calendar-search"}, {"cdXMLCalDAVInboxURL", "schedule-inbox-URL"}, {"cdXMLCalDAVLimit", "limit"},
	{"cdXMLCalDAVNResults", "nresults"}, {"cdXMLCalDAVOutboxURL", "schedule-outbox-URL"}, {"cdXMLCalDAVTest", "test"},
	{"cdXMLCalDAVURI", "urn:ietf:params:xml:ns:caldav"}, {"cdXMLCalDAVUserAddressSet", "calendar-user-address-set"},
	{"cdXMLCalDAVValidSplit", "valid-split"}, {"cdXMLCalDAVValidTimezone", "valid-timezone"}, {"cdXMLCalendar", "calendar"},
	{"cdXMLCalendarColor", "calendar-color"}, {"cdXMLCalendarData", "calendar-data"}, {"cdXMLCalendarDescription", "calendar-description"},
	{"cdXMLCalendarFreeBusySet", "calendar-free-busy-set"}, {"cdXMLCalendarOrder", "calendar-order"}, {"cdXMLCalendarServerAPSBundleID", "apsbundleid"},
	{"cdXMLCalendarServerAllowedSharingModes", "allowed-sharing-modes"}, {"cdXMLCalendarServerCanBePublished", "can-be-published"},
	{"cdXMLCalendarServerCanBeShared", "can-be-shared"}, {"cdXMLCalendarServerCategory", "category"},
	{"cdXMLCalendarServerCourierServer", "courierserver"}, {"cdXMLCalendarServerCreatedBy", "created-by"},
	{"cdXMLCalendarServerDropboxURL", "dropbox-home-URL"}, {"cdXMLCalendarServerEmailAddress", "email-address"},
	{"cdXMLCalendarServerEmailAddressSet", "email-address-set"}, {"cdXMLCalendarServerGetCTag", "getctag"}, {"cdXMLCalendarServerLanguage", "language"},
	{"cdXMLCalendarServerLastModifiedBy", "last-modified-by"}, {"cdXMLCalendarServerMatchResults", "match-results"},
	{"cdXMLCalendarServerNotificationURL", "notification-URL"}, {"cdXMLCalendarServerPhoneNumber", "phone-number"},
	{"cdXMLCalendarServerPrivateComments", "calendarserver-private-comments"}, {"cdXMLCalendarServerPublishURL", "publish-url"},
	{"cdXMLCalendarServerPushKey", "pushkey"}, {"cdXMLCalendarServerPushTransports", "push-transports"},
	{"cdXMLCalendarServerReadFreeBusy", "read-free-busy"}, {"cdXMLCalendarServerRefreshInterval", "refresh-interval"},
	{"cdXMLCalendarServerRegion", "region"}, {"cdXMLCalendarServerShared", "shared"}, {"cdXMLCalendarServerSource", "source"},
	{"cdXMLCalendarServerSubscribedStripAlarms", "subscribed-strip-alarms"},
	{"cdXMLCalendarServerSubscribedStripAttachments", "subscribed-strip-attachments"},
	{"cdXMLCalendarServerSubscribedStripTodos", "subscribed-strip-todos"}, {"cdXMLCalendarServerSubscriptionURL", "subscription-url"},
	{"cdXMLCalendarServerTitle", "title"}, {"cdXMLCalendarServerTokenURL", "token-url"}, {"cdXMLCalendarServerTransport", "transport"},
	{"cdXMLCalendarServerUID", "uid"}, {"cdXMLCalendarServerURI", "http://calendarserver.org/ns/"}, {"cdXMLCalendarServerXMPPHeartbeat", "xmpp-heartbeat"},
	{"cdXMLCalendarServerXMPPHeartbeatMinutes", "xmpp-heartbeat-minutes"}, {"cdXMLCalendarServerXMPPHeartbeatURI", "xmpp-heartbeat-uri"},
	{"cdXMLCalendarServerXMPPServer", "xmpp-server"}, {"cdXMLCalendarServerXMPPURI", "xmpp-uri"}, {"cdXMLCalendarTimeZone", "calendar-timezone"},
	{"cdXMLCardDAVAddressBook", "addressbook"}, {"cdXMLCardDAVAddressBookDescription", "addressbook-description"},
	{"cdXMLCardDAVAddressBookHomeSet", "addressbook-home-set"}, {"cdXMLCardDAVAddressBookMultiGetReport", "addressbook-multiget"},
	{"cdXMLCardDAVAddressBookQueryReport", "addressbook-query"}, {"cdXMLCardDAVAddressData", "address-data"}, {"cdXMLCardDAVAllOf", "allof"},
	{"cdXMLCardDAVAnyOf", "anyof"}, {"cdXMLCardDAVCollation", "collation"}, {"cdXMLCardDAVContains", "contains"}, {"cdXMLCardDAVDirectory", "directory"},
	{"cdXMLCardDAVDirectoryGateway", "directory-gateway"}, {"cdXMLCardDAVFilter", "filter"}, {"cdXMLCardDAVGuardianRestricted", "guardian-restricted"},
	{"cdXMLCardDAVICloudQuotaAvailable", "quota-available"}, {"cdXMLCardDAVICloudQuotaUsed", "quota-used"}, {"cdXMLCardDAVLimit", "limit"},
	{"cdXMLCardDAVMatchType", "match-type"}, {"cdXMLCardDAVMaxImageSize", "max-image-size"}, {"cdXMLCardDAVMaxResourceSize", "max-resource-size"},
	{"cdXMLCardDAVMeCard", "me-card"}, {"cdXMLCardDAVNResults", "nresults"}, {"cdXMLCardDAVName", "name"}, {"cdXMLCardDAVOtherBytes", "other-bytes"},
	{"cdXMLCardDAVPropFilter", "prop-filter"}, {"cdXMLCardDAVResourceBytes", "resource-bytes"}, {"cdXMLCardDAVResourceCount", "resource-count"},
	{"cdXMLCardDAVSearchAddressBook", "searchaddressbook"}, {"cdXMLCardDAVSyncWallpaper", "sync-wallpaper"}, {"cdXMLCardDAVTest", "test"},
	{"cdXMLCardDAVTextMatch", "text-match"}, {"cdXMLCardDAVURI", "urn:ietf:params:xml:ns:carddav"}, {"cdXMLCardDAVUnicodeCasemap", "i;unicode-casemap"},
	{"cdXMLCardDAVValidAddressData", "valid-address-data"}, {"cdXMLCollection", "collection"}, {"cdXMLComp", "comp"}, {"cdXMLCompFilter", "comp-filter"},
	{"cdXMLCoreDAVNoUIDConflict", "no-uid-conflict"}, {"cdXMLCreationDate", "creationdate"}, {"cdXMLCurrentUserPrincipal", "current-user-principal"},
	{"cdXMLCurrentUserPrivilegeSet", "current-user-privilege-set"}, {"cdXMLDAVURI", "DAV:"}, {"cdXMLDeny", "deny"}, {"cdXMLDepth", "depth"},
	{"cdXMLDescription", "description"}, {"cdXMLDisplayName", "displayname"}, {"cdXMLError", "error"}, {"cdXMLExclusive", "exclusive"},
	{"cdXMLExpandProperty", "expand-property"}, {"cdXMLExpandedGroupMemberSet", "expanded-group-member-set"}, {"cdXMLFilter", "filter"},
	{"cdXMLGetContent", "getcontent"}, {"cdXMLGetContentType", "getcontenttype"}, {"cdXMLGetETag", "getetag"}, {"cdXMLGetLastModified", "getlastmodified"},
	{"cdXMLGrant", "grant"}, {"cdXMLGroupMemberSet", "group-member-set"}, {"cdXMLGroupMembership", "group-membership"}, {"cdXMLHREF", "href"},
	{"cdXMLInclude", "include"}, {"cdXMLInherited", "inherited"}, {"cdXMLInvert", "invert"}, {"cdXMLIsFamilyCalendar", "family-shared"},
	{"cdXMLIsMarkedImmutableSharees", "never-modify-sharees"}, {"cdXMLIsMarkedUndeletable", "never-unshare"}, {"cdXMLLocation", "location"},
	{"cdXMLMMAPSEnv", "env"}, {"cdXMLMMPTag", "propertytag"}, {"cdXMLMMUserState", "user-state"}, {"cdXMLMMeBulkCRUD", "crud"},
	{"cdXMLMMeBulkDelete", "delete"}, {"cdXMLMMeBulkInsert", "insert"}, {"cdXMLMMeBulkMaxResources", "max-resources"}, {"cdXMLMMeBulkMaxSize", "max-size"},
	{"cdXMLMMeBulkRequests", "bulk-requests"}, {"cdXMLMMeBulkSimple", "simple"}, {"cdXMLMMeBulkSupported", "supported"}, {"cdXMLMMeBulkUpdate", "update"},
	{"cdXMLMMeCalURI", "http://cal.me.com/_namespace/"}, {"cdXMLMMeCtagOkay", "ctag-ok"}, {"cdXMLMMeDAVURI", "http://me.com/_namespace/"},
	{"cdXMLMMeDelete", "delete"}, {"cdXMLMMeIfMatch", "if-match"}, {"cdXMLMMeImageError", "image-error"},
	{"cdXMLMMeInvalidImageType", "invalid-image-type"}, {"cdXMLMMeMaxImageSize", "max-image-size"}, {"cdXMLMMeMultiPut", "multiput"},
	{"cdXMLMMeResource", "resource"}, {"cdXMLMMeXMPPDAVURL", "urn:mobileme:davservices"}, {"cdXMLMatch", "match"},
	{"cdXMLMaxAttendeesPerInstance", "max-attendees-per-instance"}, {"cdXMLMaxResources", "max-resources"}, {"cdXMLMkcol", "mkcol"},
	{"cdXMLMkcolResponse", "mkcol-response"}, {"cdXMLMultiGet", "multiget"}, {"cdXMLMultiStatus", "multistatus"}, {"cdXMLMute", "mute"},
	{"cdXMLName", "name"}, {"cdXMLNameSpace", "namespace"}, {"cdXMLNotification", "notification"},
	{"cdXMLNumberOfMatchesWithinLimits", "number-of-matches-within-limits"}, {"cdXMLOpaque", "opaque"}, {"cdXMLOwner", "owner"},
	{"cdXMLParamFilter", "param-filter"}, {"cdXMLPrincipal", "principal"}, {"cdXMLPrincipalCollectionSet", "principal-collection-set"},
	{"cdXMLPrincipalMatch", "principal-match"}, {"cdXMLPrincipalPropertySearch", "principal-property-search"},
	{"cdXMLPrincipalSearchProperty", "principal-search-property"}, {"cdXMLPrincipalSearchPropertySet", "principal-search-property-set"},
	{"cdXMLPrincipalURL", "principal-URL"}, {"cdXMLPrivilege", "privilege"}, {"cdXMLProp", "prop"}, {"cdXMLPropFilter", "prop-filter"},
	{"cdXMLPropFind", "propfind"}, {"cdXMLPropName", "propname"}, {"cdXMLPropStat", "propstat"}, {"cdXMLProperty", "property"},
	{"cdXMLPropertySearch", "property-search"}, {"cdXMLPropertyUpdate", "propertyupdate"}, {"cdXMLProtected", "protected"},
	{"cdXMLQuotaAvailable", "quota-available-bytes"}, {"cdXMLQuotaExceeded", "quota-not-exceeded"}, {"cdXMLQuotaUsed", "quota-used-bytes"},
	{"cdXMLRead", "read"}, {"cdXMLReadACL", "read-acl"}, {"cdXMLReadCurrentUserPrivilegeSet", "read-current-user-privilege-set"},
	{"cdXMLRefreshRate", "refreshrate"}, {"cdXMLRemove", "remove"}, {"cdXMLReport", "report"}, {"cdXMLResourceID", "resource-id"},
	{"cdXMLResourceType", "resourcetype"}, {"cdXMLResponse", "response"}, {"cdXMLResponseDescription", "responsedescription"},
	{"cdXMLScheduleCalendarTransp", "schedule-calendar-transp"}, {"cdXMLScheduleDefaultCalendarURL", "schedule-default-calendar-URL"},
	{"cdXMLScheduleInbox", "schedule-inbox"}, {"cdXMLScheduleOutbox", "schedule-outbox"}, {"cdXMLSelf", "self"}, {"cdXMLSet", "set"},
	{"cdXMLStatus", "status"}, {"cdXMLSubscribed", "subscribed"}, {"cdXMLSupportedCalendarComponentSet", "supported-calendar-component-set"},
	{"cdXMLSupportedReport", "supported-report"}, {"cdXMLSupportedReportSet", "supported-report-set"}, {"cdXMLSyncCollection", "sync-collection"},
	{"cdXMLSyncLevel", "sync-level"}, {"cdXMLSyncToken", "sync-token"}, {"cdXMLTimeRange", "time-range"}, {"cdXMLTransparent", "transparent"},
	{"cdXMLUnauthenticated", "unauthenticated"}, {"cdXMLUnbind", "unbind"}, {"cdXMLUnlock", "unlock"}, {"cdXMLValidSyncToken", "valid-sync-token"},
	{"cdXMLWrite", "write"}, {"cdXMLWriteACL", "write-acl"}, {"cdXMLWriteContent", "write-content"}, {"cdXMLWriteProperties", "write-properties"},
	{"cdXMLiCalURI", "http://apple.com/ns/ical/"}, {"kCDVRedirectReasonKey", "kCDVRedirectReasonKey"}, {"kCDVRedirectURLKey", "kCDVRedirectURLKey"},
};

static const char *const kFunctions[] = {
	"CDVAbstractMethod", "CDVAppleClientInfoString", "CDVCleanedStringsFromResponseHeaders", "CDVDefaultUserAgent", "CDVExtractValuesFromRedirectString",
	"CDVHTTPStatusCodeAsStatusString", "CDVHTTPStatusCodeFromStatusLine", 
	"CDVInheritedInitializerUsageDisallowed", "CDVLog", "CDVPLog",
	"CDVRelativeOrderHeaderString", "CDVRunLoopModesToPerformDelayedSelectorsIn", "CDVRunLoopModesToPerformDelayedSelectorsInFromRunLoop",
	"CDVUnimplemented", "_CoreDAVSecCopyIdentityFromPersist", "_CoreDAVSecDeleteIdentityByPersistentRef",
	"_CoreDAVSecIdentityCopySSLClientAuthenticationChain", "_systemVersionDict", "initializeLibXMLParser",
};

enum {
	kExpectedCount = (int)(sizeof(kExpectedSyms) / sizeof(kExpectedSyms[0])),
	kStringCount = (int)(sizeof(kExpectedStrings) / sizeof(kExpectedStrings[0])),
	kFunctionCount = (int)(sizeof(kFunctions) / sizeof(kFunctions[0])),
	kClassCount = 112,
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
	uint32_t has_sys = 0, has_objc = 0, has_fnd = 0, nextdef = 0;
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
	if (off != mh->sizeofcmds || id_n != 1 || extra_n != 0 || load_n != 3 || has_sys != 1 || has_objc != 1 ||
	    has_fnd != 1 || sym_n != 1 || dysym_n != 1 || nextdef != kExpectedCount || csig_n != 1 || csig_ok != 1) {
		fprintf(stderr, "FAIL macho: id=%u load=%u(%u,%u,%u) extra=%u nextdef=%u csig=%u/%u\n",
		        id_n, load_n, has_sys, has_objc, has_fnd, extra_n, nextdef, csig_ok, csig_n);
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
	{"CardDAVAddressBookContainer", "CoreDAVContainer"},
	{"CardDAVBulkChangeTask", "CoreDAVBulkChangeTask"},
	{"CardDAVBulkUploadTaskGroup", "CoreDAVBulkUploadTaskGroup"},
	{"CardDAVFolderGetTask", "CoreDAVGetTask"},
	{"CardDAVFolderInfoTaskGroup", "CoreDAVContainerInfoTaskGroup"},
	{"CardDAVFolderMultiGetTask", "CoreDAVContainerMultiGetTask"},
	{"CardDAVFolderQueryTask", "CoreDAVContainerQueryTask"},
	{"CardDAVFolderSyncTaskGroup", "CoreDAVContainerSyncTaskGroup"},
	{"CardDAVGetAccountPropertiesTaskGroup", "CoreDAVGetAccountPropertiesTaskGroup"},
	{"CardDAVMultiPutTask", "CoreDAVMultiPutTask"},
	{"CardDAVUpdateMeCardTaskGroup", "CoreDAVTaskGroup"},
	{"CoreDAVACEItem", "CoreDAVItem"},
	{"CoreDAVACLItem", "CoreDAVItem"},
	{"CoreDAVACLTask", "CoreDAVTask"},
	{"CoreDAVActionBackedTask", "CoreDAVTask"},
	{"CoreDAVBulkChangeTask", "CoreDAVTask"},
	{"CoreDAVBulkRequestsItem", "CoreDAVItem"},
	{"CoreDAVBulkRequestsSetItem", "CoreDAVItem"},
	{"CoreDAVBulkRequestsSupportedItem", "CoreDAVItem"},
	{"CoreDAVBulkUploadTaskGroup", "CoreDAVTaskGroup"},
	{"CoreDAVCalendarServerEmailAddressSetItem", "CoreDAVItem"},
	{"CoreDAVCalendarServerPushTransportsItem", "CoreDAVItem"},
	{"CoreDAVCalendarServerTransportItem", "CoreDAVItem"},
	{"CoreDAVContainerInfoSyncTaskGroup", "CoreDAVTaskGroup"},
	{"CoreDAVContainerInfoTaskGroup", "CoreDAVTaskGroup"},
	{"CoreDAVContainerMultiGetTask", "CoreDAVTask"},
	{"CoreDAVContainerQueryTask", "CoreDAVTask"},
	{"CoreDAVContainerSyncTaskGroup", "CoreDAVTaskGroup"},
	{"CoreDAVCopyOrMoveTask", "CoreDAVTask"},
	{"CoreDAVCopyTask", "CoreDAVCopyOrMoveTask"},
	{"CoreDAVCurrentUserPrincipalItem", "CoreDAVItem"},
	{"CoreDAVCurrentUserPrivilegeSetItem", "CoreDAVItem"},
	{"CoreDAVDeleteTask", "CoreDAVActionBackedTask"},
	{"CoreDAVDenyItem", "CoreDAVItem"},
	{"CoreDAVDiscoveryTaskGroup", "CoreDAVTaskGroup"},
	{"CoreDAVErrorItem", "CoreDAVItem"},
	{"CoreDAVExpandPropertiesTask", "CoreDAVPropertyFindBaseTask"},
	{"CoreDAVFolderContentsMultiGetTask", "CoreDAVContainerMultiGetTask"},
	{"CoreDAVGetAccountPropertiesTaskGroup", "CoreDAVTaskGroup"},
	{"CoreDAVGetTask", "CoreDAVTask"},
	{"CoreDAVGetToFileTask", "CoreDAVGetTask"},
	{"CoreDAVGrantItem", "CoreDAVItem"},
	{"CoreDAVHeadTask", "CoreDAVTask"},
	{"CoreDAVHrefItem", "CoreDAVLeafItem"},
	{"CoreDAVICloudQuotaItem", "CoreDAVItem"},
	{"CoreDAVInvertItem", "CoreDAVItem"},
	{"CoreDAVItemWithHrefChildItem", "CoreDAVItem"},
	{"CoreDAVItemWithHrefChildItemTolerateBarePayload", "CoreDAVItemWithHrefChildItem"},
	{"CoreDAVItemWithHrefChildren", "CoreDAVItem"},
	{"CoreDAVItemWithNoChildren", "CoreDAVItem"},
	{"CoreDAVLeafItem", "CoreDAVItem"},
	{"CoreDAVMatchResultsItem", "CoreDAVItem"},
	{"CoreDAVMkcolResponseItem", "CoreDAVItem"},
	{"CoreDAVMkcolTask", "CoreDAVActionBackedTask"},
	{"CoreDAVMoveTask", "CoreDAVCopyOrMoveTask"},
	{"CoreDAVMoveWithFallbackTaskGroup", "CoreDAVTaskGroup"},
	{"CoreDAVMultiGetWithFallbackTaskGroup", "CoreDAVTaskGroup"},
	{"CoreDAVMultiMoveWithFallbackTaskGroup", "CoreDAVTaskGroup"},
	{"CoreDAVMultiPutTask", "CoreDAVTask"},
	{"CoreDAVMultiStatusItem", "CoreDAVItem"},
	{"CoreDAVOctetStreamToFileParser", "CoreDAVOctetStreamParser"},
	{"CoreDAVOptionsTask", "CoreDAVTask"},
	{"CoreDAVOrderedAction", "CoreDAVAction"},
	{"CoreDAVPostOrPutTask", "CoreDAVActionBackedTask"},
	{"CoreDAVPostTask", "CoreDAVPostOrPutTask"},
	{"CoreDAVPrincipalItem", "CoreDAVItem"},
	{"CoreDAVPrincipalPropertySearchTask", "CoreDAVPropertyFindBaseTask"},
	{"CoreDAVPrincipalSearchPropertyItem", "CoreDAVItem"},
	{"CoreDAVPrincipalSearchPropertySetItem", "CoreDAVItem"},
	{"CoreDAVPrincipalSearchPropertySetTask", "CoreDAVTask"},
	{"CoreDAVPropFindItem", "CoreDAVItem"},
	{"CoreDAVPropFindTask", "CoreDAVPropertyFindBaseTask"},
	{"CoreDAVPropPatchTask", "CoreDAVActionBackedTask"},
	{"CoreDAVPropStatItem", "CoreDAVItem"},
	{"CoreDAVPropertyFindBaseTask", "CoreDAVTask"},
	{"CoreDAVPropertySearchItem", "CoreDAVItem"},
	{"CoreDAVPropertyUpdateItem", "CoreDAVItem"},
	{"CoreDAVPutStreamTask", "CoreDAVPutTask"},
	{"CoreDAVPutTask", "CoreDAVPostOrPutTask"},
	{"CoreDAVRecursiveContainerSyncTaskGroup", "CoreDAVTaskGroup"},
	{"CoreDAVRemoveItem", "CoreDAVItem"},
	{"CoreDAVResourceTypeItem", "CoreDAVItem"},
	{"CoreDAVResponseItem", "CoreDAVItem"},
	{"CoreDAVSRVLookupTask", "CoreDAVTask"},
	{"CoreDAVSetItem", "CoreDAVItem"},
	{"CoreDAVSupportedReportItem", "CoreDAVItem"},
	{"CoreDAVSupportedReportSetItem", "CoreDAVItem"},
	{"CoreDAVSyncReportItem", "CoreDAVMultiStatusItem"},
	{"CoreDAVSyncReportTask", "CoreDAVPropertyFindBaseTask"},
	{"CoreDAVUpdateACLTaskGroup", "CoreDAVTaskGroup"},
	{"CoreDAVValidatePrincipalsTaskGroup", "CoreDAVTaskGroup"},
	{"CoreDAVXMLParser", "NSXMLParser"},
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
	f += check_fwd_pipe((id)cls, NSSelectorFromString(@"cdavPipeClsDirSel"), 1, name) + check_fwd_pipe((id)cls, NSSelectorFromString(@"cdavPipeClsIndSel"), 0, name);
	f += check_fwd_pipe(inst, NSSelectorFromString(@"cdavPipeInstDirSel"), 1, name) + check_fwd_pipe(inst, NSSelectorFromString(@"cdavPipeInstIndSel"), 0, name);
	f += check_fwd_closed((id)cls, NSSelectorFromString(@"cdavClosedClsDirSel"), 1, name) + check_fwd_closed((id)cls, NSSelectorFromString(@"cdavClosedClsIndSel"), 0, name);
	f += check_fwd_closed(inst, NSSelectorFromString(@"cdavClosedInstDirSel"), 1, name) + check_fwd_closed(inst, NSSelectorFromString(@"cdavClosedInstIndSel"), 0, name);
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
		for (int i = 0; i < kFunctionCount; ++i) {
			void *(*fn)(void) = (void *(*)(void))dlsym(h, kFunctions[i]);
			f += check_sym_owner((void *)fn, hdr, kFunctions[i]);
			if (fn && fn()) { fprintf(stderr, "FAIL %s returned a value\n", kFunctions[i]); ++f; }
		}
		for (NSInteger c = -1; c <= 700; ++c)
			if (CDVHTTPStatusCodeRepresentsRedirection(c) != (c >= 300 && c < 400) || CDVHTTPStatusCodeRepresentsClientError(c) != (c >= 400 && c < 500) ||
			    CDVHTTPStatusCodeRepresentsServerError(c) != (c >= 500 && c < 600)) { fprintf(stderr, "FAIL status code %ld\n", (long)c); ++f; }
		if (strcmp(cdXMLVersion, "1.0") != 0 || strcmp(cdXMLEncoding, "utf-8") != 0) { fprintf(stderr, "FAIL C constants\n"); ++f; }
		int classes = 0;
		for (int i = 0; i < kExpectedCount; ++i) {
			if (strncmp(kExpectedSyms[i], "_OBJC_CLASS_$_", 14) != 0) continue;
			f += check_class(h, hdr, kExpectedSyms[i] + 14); ++classes;
		}
		if (classes != kClassCount) { fprintf(stderr, "FAIL class table\n"); ++f; }
		dlclose(h);
		if (f != 0) { fprintf(stderr, "FAIL coredav_test: %d\n", f); return 1; }
		printf("PASS: coredav_test\n");
		return 0;
	}
}
