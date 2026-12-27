/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <CoreDAV/CoreDAV.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "CoreDAV.m must be compiled with MRC (-fno-objc-arc)"
#endif

COREDAV_EXPORT NSString * const CalDAVHTTPHeader_XAppleDAVPushToken = @"X-Apple-DAV-Pushtoken";
COREDAV_EXPORT NSString * const CoreDAVErrorDomain = @"CoreDAVErrorDomain";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_Accept = @"Accept";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_AcceptCharset = @"Accept-Charset";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_AcceptEncoding = @"Accept-Encoding";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_AcceptLanguage = @"Accept-Language";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_AcceptRanges = @"Accept-Ranges";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_Age = @"Age";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_Allow = @"Allow";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_AppleClientInfo = @"X-Apple-Client-Info";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_Authorization = @"Authorization";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_Brief = @"Brief";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_CacheControl = @"Cache-Control";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_Connection = @"Connection";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_ContentDisposition = @"Content-Disposition";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_ContentEncoding = @"Content-Encoding";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_ContentLanguage = @"Content-Language";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_ContentLength = @"Content-Length";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_ContentLocation = @"Content-Location";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_ContentMD5 = @"Content-MD5";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_ContentRange = @"Content-Range";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_ContentType = @"Content-Type";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_DAV = @"DAV";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_Date = @"Date";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_Depth = @"Depth";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_Destination = @"Destination";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_ETag = @"ETag";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_Expect = @"Expect";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_Expires = @"Expires";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_From = @"From";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_Host = @"Host";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_If = @"If";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_IfMatch = @"If-Match";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_IfModifiedSince = @"If-Modified-Since";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_IfNoneMatch = @"If-None-Match";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_IfRange = @"If-Range";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_IfUnmodifiedSince = @"If-Unmodified-Since";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_Label = @"Label";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_LastModified = @"Last-Modified";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_Location = @"Location";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_LockToken = @"Lock-Token";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_MaxForwards = @"Max-Forwards";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_Overwrite = @"Overwrite";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_Position = @"Position";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_Pragma = @"Pragma";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_Prefer = @"Prefer";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_ProxyAuthenticate = @"Proxy-Authenticate";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_ProxyAuthorization = @"Proxy-Authorization";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_Range = @"Range";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_Referer = @"Referer";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_RetryAfter = @"Retry-After";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_Server = @"Server";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_TE = @"TE";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_TimeOut = @"TimeOut";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_Trailer = @"Trailer";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_TransferEncoding = @"Transfer-Encoding";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_Upgrade = @"Upgrade";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_UserAgent = @"User-Agent";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_Vary = @"Vary";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_Via = @"Via";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_WWWAuthenticate = @"WWW-Authenticate";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_Warning = @"Warning";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_XAcceptClientEncoding = @"X-Accept-Client-Encoding";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_XClientToken = @"X-ClientToken";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_XClientTokenRequest = @"X-ClientToken-Request";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_XGuardianRestrictedRelaxed = @"X-mme-guardian-restricted-relaxed";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_XMobileMeDAVOptions = @"X-MobileMe-DAV-Options";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeader_XWebLoginRequired = @"X-Web-Login-Required";
COREDAV_EXPORT NSString * const CoreDAVHTTPHeaders = @"CoreDAVHTTPHeaders";
COREDAV_EXPORT NSString * const CoreDAVHTTPStatusErrorDomain = @"CoreDAVHTTPStatusErrorDomain";
COREDAV_EXPORT NSString * const cdXMLACE = @"ace";
COREDAV_EXPORT NSString * const cdXMLACL = @"acl";
COREDAV_EXPORT NSString * const cdXMLACLPrincipalPropertySet = @"acl-principal-prop-set";
COREDAV_EXPORT NSString * const cdXMLAddMember = @"add-member";
COREDAV_EXPORT NSString * const cdXMLAll = @"all";
COREDAV_EXPORT NSString * const cdXMLAllProp = @"allprop";
COREDAV_EXPORT NSString * const cdXMLAppleBookmarksURI = @"urn:apple:bookmarks";
COREDAV_EXPORT NSString * const cdXMLAppleExtraAttributes = @"extra-attributes";
COREDAV_EXPORT NSString * const cdXMLApplyToPrincipalCollectionSet = @"apply-to-principal-collection-set";
COREDAV_EXPORT NSString * const cdXMLAuthenticated = @"authenticated";
COREDAV_EXPORT NSString * const cdXMLBind = @"bind";
COREDAV_EXPORT NSString * const cdXMLCalDAVAnyOf = @"anyof";
COREDAV_EXPORT NSString * const cdXMLCalDAVCalendarFreeBusyReport = @"free-busy-query";
COREDAV_EXPORT NSString * const cdXMLCalDAVCalendarHomeSet = @"calendar-home-set";
COREDAV_EXPORT NSString * const cdXMLCalDAVCalendarMultiGetReport = @"calendar-multiget";
COREDAV_EXPORT NSString * const cdXMLCalDAVCalendarQueryReport = @"calendar-query";
COREDAV_EXPORT NSString * const cdXMLCalDAVCalendarSearchReport = @"calendar-search";
COREDAV_EXPORT NSString * const cdXMLCalDAVInboxURL = @"schedule-inbox-URL";
COREDAV_EXPORT NSString * const cdXMLCalDAVLimit = @"limit";
COREDAV_EXPORT NSString * const cdXMLCalDAVNResults = @"nresults";
COREDAV_EXPORT NSString * const cdXMLCalDAVOutboxURL = @"schedule-outbox-URL";
COREDAV_EXPORT NSString * const cdXMLCalDAVTest = @"test";
COREDAV_EXPORT NSString * const cdXMLCalDAVURI = @"urn:ietf:params:xml:ns:caldav";
COREDAV_EXPORT NSString * const cdXMLCalDAVUserAddressSet = @"calendar-user-address-set";
COREDAV_EXPORT NSString * const cdXMLCalDAVValidSplit = @"valid-split";
COREDAV_EXPORT NSString * const cdXMLCalDAVValidTimezone = @"valid-timezone";
COREDAV_EXPORT NSString * const cdXMLCalendar = @"calendar";
COREDAV_EXPORT NSString * const cdXMLCalendarColor = @"calendar-color";
COREDAV_EXPORT NSString * const cdXMLCalendarData = @"calendar-data";
COREDAV_EXPORT NSString * const cdXMLCalendarDescription = @"calendar-description";
COREDAV_EXPORT NSString * const cdXMLCalendarFreeBusySet = @"calendar-free-busy-set";
COREDAV_EXPORT NSString * const cdXMLCalendarOrder = @"calendar-order";
COREDAV_EXPORT NSString * const cdXMLCalendarServerAPSBundleID = @"apsbundleid";
COREDAV_EXPORT NSString * const cdXMLCalendarServerAllowedSharingModes = @"allowed-sharing-modes";
COREDAV_EXPORT NSString * const cdXMLCalendarServerCanBePublished = @"can-be-published";
COREDAV_EXPORT NSString * const cdXMLCalendarServerCanBeShared = @"can-be-shared";
COREDAV_EXPORT NSString * const cdXMLCalendarServerCategory = @"category";
COREDAV_EXPORT NSString * const cdXMLCalendarServerCourierServer = @"courierserver";
COREDAV_EXPORT NSString * const cdXMLCalendarServerCreatedBy = @"created-by";
COREDAV_EXPORT NSString * const cdXMLCalendarServerDropboxURL = @"dropbox-home-URL";
COREDAV_EXPORT NSString * const cdXMLCalendarServerEmailAddress = @"email-address";
COREDAV_EXPORT NSString * const cdXMLCalendarServerEmailAddressSet = @"email-address-set";
COREDAV_EXPORT NSString * const cdXMLCalendarServerGetCTag = @"getctag";
COREDAV_EXPORT NSString * const cdXMLCalendarServerLanguage = @"language";
COREDAV_EXPORT NSString * const cdXMLCalendarServerLastModifiedBy = @"last-modified-by";
COREDAV_EXPORT NSString * const cdXMLCalendarServerMatchResults = @"match-results";
COREDAV_EXPORT NSString * const cdXMLCalendarServerNotificationURL = @"notification-URL";
COREDAV_EXPORT NSString * const cdXMLCalendarServerPhoneNumber = @"phone-number";
COREDAV_EXPORT NSString * const cdXMLCalendarServerPrivateComments = @"calendarserver-private-comments";
COREDAV_EXPORT NSString * const cdXMLCalendarServerPublishURL = @"publish-url";
COREDAV_EXPORT NSString * const cdXMLCalendarServerPushKey = @"pushkey";
COREDAV_EXPORT NSString * const cdXMLCalendarServerPushTransports = @"push-transports";
COREDAV_EXPORT NSString * const cdXMLCalendarServerReadFreeBusy = @"read-free-busy";
COREDAV_EXPORT NSString * const cdXMLCalendarServerRefreshInterval = @"refresh-interval";
COREDAV_EXPORT NSString * const cdXMLCalendarServerRegion = @"region";
COREDAV_EXPORT NSString * const cdXMLCalendarServerShared = @"shared";
COREDAV_EXPORT NSString * const cdXMLCalendarServerSource = @"source";
COREDAV_EXPORT NSString * const cdXMLCalendarServerSubscribedStripAlarms = @"subscribed-strip-alarms";
COREDAV_EXPORT NSString * const cdXMLCalendarServerSubscribedStripAttachments = @"subscribed-strip-attachments";
COREDAV_EXPORT NSString * const cdXMLCalendarServerSubscribedStripTodos = @"subscribed-strip-todos";
COREDAV_EXPORT NSString * const cdXMLCalendarServerSubscriptionURL = @"subscription-url";
COREDAV_EXPORT NSString * const cdXMLCalendarServerTitle = @"title";
COREDAV_EXPORT NSString * const cdXMLCalendarServerTokenURL = @"token-url";
COREDAV_EXPORT NSString * const cdXMLCalendarServerTransport = @"transport";
COREDAV_EXPORT NSString * const cdXMLCalendarServerUID = @"uid";
COREDAV_EXPORT NSString * const cdXMLCalendarServerURI = @"http://calendarserver.org/ns/";
COREDAV_EXPORT NSString * const cdXMLCalendarServerXMPPHeartbeat = @"xmpp-heartbeat";
COREDAV_EXPORT NSString * const cdXMLCalendarServerXMPPHeartbeatMinutes = @"xmpp-heartbeat-minutes";
COREDAV_EXPORT NSString * const cdXMLCalendarServerXMPPHeartbeatURI = @"xmpp-heartbeat-uri";
COREDAV_EXPORT NSString * const cdXMLCalendarServerXMPPServer = @"xmpp-server";
COREDAV_EXPORT NSString * const cdXMLCalendarServerXMPPURI = @"xmpp-uri";
COREDAV_EXPORT NSString * const cdXMLCalendarTimeZone = @"calendar-timezone";
COREDAV_EXPORT NSString * const cdXMLCardDAVAddressBook = @"addressbook";
COREDAV_EXPORT NSString * const cdXMLCardDAVAddressBookDescription = @"addressbook-description";
COREDAV_EXPORT NSString * const cdXMLCardDAVAddressBookHomeSet = @"addressbook-home-set";
COREDAV_EXPORT NSString * const cdXMLCardDAVAddressBookMultiGetReport = @"addressbook-multiget";
COREDAV_EXPORT NSString * const cdXMLCardDAVAddressBookQueryReport = @"addressbook-query";
COREDAV_EXPORT NSString * const cdXMLCardDAVAddressData = @"address-data";
COREDAV_EXPORT NSString * const cdXMLCardDAVAllOf = @"allof";
COREDAV_EXPORT NSString * const cdXMLCardDAVAnyOf = @"anyof";
COREDAV_EXPORT NSString * const cdXMLCardDAVCollation = @"collation";
COREDAV_EXPORT NSString * const cdXMLCardDAVContains = @"contains";
COREDAV_EXPORT NSString * const cdXMLCardDAVDirectory = @"directory";
COREDAV_EXPORT NSString * const cdXMLCardDAVDirectoryGateway = @"directory-gateway";
COREDAV_EXPORT NSString * const cdXMLCardDAVFilter = @"filter";
COREDAV_EXPORT NSString * const cdXMLCardDAVGuardianRestricted = @"guardian-restricted";
COREDAV_EXPORT NSString * const cdXMLCardDAVICloudQuotaAvailable = @"quota-available";
COREDAV_EXPORT NSString * const cdXMLCardDAVICloudQuotaUsed = @"quota-used";
COREDAV_EXPORT NSString * const cdXMLCardDAVLimit = @"limit";
COREDAV_EXPORT NSString * const cdXMLCardDAVMatchType = @"match-type";
COREDAV_EXPORT NSString * const cdXMLCardDAVMaxImageSize = @"max-image-size";
COREDAV_EXPORT NSString * const cdXMLCardDAVMaxResourceSize = @"max-resource-size";
COREDAV_EXPORT NSString * const cdXMLCardDAVMeCard = @"me-card";
COREDAV_EXPORT NSString * const cdXMLCardDAVNResults = @"nresults";
COREDAV_EXPORT NSString * const cdXMLCardDAVName = @"name";
COREDAV_EXPORT NSString * const cdXMLCardDAVOtherBytes = @"other-bytes";
COREDAV_EXPORT NSString * const cdXMLCardDAVPropFilter = @"prop-filter";
COREDAV_EXPORT NSString * const cdXMLCardDAVResourceBytes = @"resource-bytes";
COREDAV_EXPORT NSString * const cdXMLCardDAVResourceCount = @"resource-count";
COREDAV_EXPORT NSString * const cdXMLCardDAVSearchAddressBook = @"searchaddressbook";
COREDAV_EXPORT NSString * const cdXMLCardDAVSyncWallpaper = @"sync-wallpaper";
COREDAV_EXPORT NSString * const cdXMLCardDAVTest = @"test";
COREDAV_EXPORT NSString * const cdXMLCardDAVTextMatch = @"text-match";
COREDAV_EXPORT NSString * const cdXMLCardDAVURI = @"urn:ietf:params:xml:ns:carddav";
COREDAV_EXPORT NSString * const cdXMLCardDAVUnicodeCasemap = @"i;unicode-casemap";
COREDAV_EXPORT NSString * const cdXMLCardDAVValidAddressData = @"valid-address-data";
COREDAV_EXPORT NSString * const cdXMLCollection = @"collection";
COREDAV_EXPORT NSString * const cdXMLComp = @"comp";
COREDAV_EXPORT NSString * const cdXMLCompFilter = @"comp-filter";
COREDAV_EXPORT NSString * const cdXMLCoreDAVNoUIDConflict = @"no-uid-conflict";
COREDAV_EXPORT NSString * const cdXMLCreationDate = @"creationdate";
COREDAV_EXPORT NSString * const cdXMLCurrentUserPrincipal = @"current-user-principal";
COREDAV_EXPORT NSString * const cdXMLCurrentUserPrivilegeSet = @"current-user-privilege-set";
COREDAV_EXPORT NSString * const cdXMLDAVURI = @"DAV:";
COREDAV_EXPORT NSString * const cdXMLDeny = @"deny";
COREDAV_EXPORT NSString * const cdXMLDepth = @"depth";
COREDAV_EXPORT NSString * const cdXMLDescription = @"description";
COREDAV_EXPORT NSString * const cdXMLDisplayName = @"displayname";
COREDAV_EXPORT NSString * const cdXMLError = @"error";
COREDAV_EXPORT NSString * const cdXMLExclusive = @"exclusive";
COREDAV_EXPORT NSString * const cdXMLExpandProperty = @"expand-property";
COREDAV_EXPORT NSString * const cdXMLExpandedGroupMemberSet = @"expanded-group-member-set";
COREDAV_EXPORT NSString * const cdXMLFilter = @"filter";
COREDAV_EXPORT NSString * const cdXMLGetContent = @"getcontent";
COREDAV_EXPORT NSString * const cdXMLGetContentType = @"getcontenttype";
COREDAV_EXPORT NSString * const cdXMLGetETag = @"getetag";
COREDAV_EXPORT NSString * const cdXMLGetLastModified = @"getlastmodified";
COREDAV_EXPORT NSString * const cdXMLGrant = @"grant";
COREDAV_EXPORT NSString * const cdXMLGroupMemberSet = @"group-member-set";
COREDAV_EXPORT NSString * const cdXMLGroupMembership = @"group-membership";
COREDAV_EXPORT NSString * const cdXMLHREF = @"href";
COREDAV_EXPORT NSString * const cdXMLInclude = @"include";
COREDAV_EXPORT NSString * const cdXMLInherited = @"inherited";
COREDAV_EXPORT NSString * const cdXMLInvert = @"invert";
COREDAV_EXPORT NSString * const cdXMLIsFamilyCalendar = @"family-shared";
COREDAV_EXPORT NSString * const cdXMLIsMarkedImmutableSharees = @"never-modify-sharees";
COREDAV_EXPORT NSString * const cdXMLIsMarkedUndeletable = @"never-unshare";
COREDAV_EXPORT NSString * const cdXMLLocation = @"location";
COREDAV_EXPORT NSString * const cdXMLMMAPSEnv = @"env";
COREDAV_EXPORT NSString * const cdXMLMMPTag = @"propertytag";
COREDAV_EXPORT NSString * const cdXMLMMUserState = @"user-state";
COREDAV_EXPORT NSString * const cdXMLMMeBulkCRUD = @"crud";
COREDAV_EXPORT NSString * const cdXMLMMeBulkDelete = @"delete";
COREDAV_EXPORT NSString * const cdXMLMMeBulkInsert = @"insert";
COREDAV_EXPORT NSString * const cdXMLMMeBulkMaxResources = @"max-resources";
COREDAV_EXPORT NSString * const cdXMLMMeBulkMaxSize = @"max-size";
COREDAV_EXPORT NSString * const cdXMLMMeBulkRequests = @"bulk-requests";
COREDAV_EXPORT NSString * const cdXMLMMeBulkSimple = @"simple";
COREDAV_EXPORT NSString * const cdXMLMMeBulkSupported = @"supported";
COREDAV_EXPORT NSString * const cdXMLMMeBulkUpdate = @"update";
COREDAV_EXPORT NSString * const cdXMLMMeCalURI = @"http://cal.me.com/_namespace/";
COREDAV_EXPORT NSString * const cdXMLMMeCtagOkay = @"ctag-ok";
COREDAV_EXPORT NSString * const cdXMLMMeDAVURI = @"http://me.com/_namespace/";
COREDAV_EXPORT NSString * const cdXMLMMeDelete = @"delete";
COREDAV_EXPORT NSString * const cdXMLMMeIfMatch = @"if-match";
COREDAV_EXPORT NSString * const cdXMLMMeImageError = @"image-error";
COREDAV_EXPORT NSString * const cdXMLMMeInvalidImageType = @"invalid-image-type";
COREDAV_EXPORT NSString * const cdXMLMMeMaxImageSize = @"max-image-size";
COREDAV_EXPORT NSString * const cdXMLMMeMultiPut = @"multiput";
COREDAV_EXPORT NSString * const cdXMLMMeResource = @"resource";
COREDAV_EXPORT NSString * const cdXMLMMeXMPPDAVURL = @"urn:mobileme:davservices";
COREDAV_EXPORT NSString * const cdXMLMatch = @"match";
COREDAV_EXPORT NSString * const cdXMLMaxAttendeesPerInstance = @"max-attendees-per-instance";
COREDAV_EXPORT NSString * const cdXMLMaxResources = @"max-resources";
COREDAV_EXPORT NSString * const cdXMLMkcol = @"mkcol";
COREDAV_EXPORT NSString * const cdXMLMkcolResponse = @"mkcol-response";
COREDAV_EXPORT NSString * const cdXMLMultiGet = @"multiget";
COREDAV_EXPORT NSString * const cdXMLMultiStatus = @"multistatus";
COREDAV_EXPORT NSString * const cdXMLMute = @"mute";
COREDAV_EXPORT NSString * const cdXMLName = @"name";
COREDAV_EXPORT NSString * const cdXMLNameSpace = @"namespace";
COREDAV_EXPORT NSString * const cdXMLNotification = @"notification";
COREDAV_EXPORT NSString * const cdXMLNumberOfMatchesWithinLimits = @"number-of-matches-within-limits";
COREDAV_EXPORT NSString * const cdXMLOpaque = @"opaque";
COREDAV_EXPORT NSString * const cdXMLOwner = @"owner";
COREDAV_EXPORT NSString * const cdXMLParamFilter = @"param-filter";
COREDAV_EXPORT NSString * const cdXMLPrincipal = @"principal";
COREDAV_EXPORT NSString * const cdXMLPrincipalCollectionSet = @"principal-collection-set";
COREDAV_EXPORT NSString * const cdXMLPrincipalMatch = @"principal-match";
COREDAV_EXPORT NSString * const cdXMLPrincipalPropertySearch = @"principal-property-search";
COREDAV_EXPORT NSString * const cdXMLPrincipalSearchProperty = @"principal-search-property";
COREDAV_EXPORT NSString * const cdXMLPrincipalSearchPropertySet = @"principal-search-property-set";
COREDAV_EXPORT NSString * const cdXMLPrincipalURL = @"principal-URL";
COREDAV_EXPORT NSString * const cdXMLPrivilege = @"privilege";
COREDAV_EXPORT NSString * const cdXMLProp = @"prop";
COREDAV_EXPORT NSString * const cdXMLPropFilter = @"prop-filter";
COREDAV_EXPORT NSString * const cdXMLPropFind = @"propfind";
COREDAV_EXPORT NSString * const cdXMLPropName = @"propname";
COREDAV_EXPORT NSString * const cdXMLPropStat = @"propstat";
COREDAV_EXPORT NSString * const cdXMLProperty = @"property";
COREDAV_EXPORT NSString * const cdXMLPropertySearch = @"property-search";
COREDAV_EXPORT NSString * const cdXMLPropertyUpdate = @"propertyupdate";
COREDAV_EXPORT NSString * const cdXMLProtected = @"protected";
COREDAV_EXPORT NSString * const cdXMLQuotaAvailable = @"quota-available-bytes";
COREDAV_EXPORT NSString * const cdXMLQuotaExceeded = @"quota-not-exceeded";
COREDAV_EXPORT NSString * const cdXMLQuotaUsed = @"quota-used-bytes";
COREDAV_EXPORT NSString * const cdXMLRead = @"read";
COREDAV_EXPORT NSString * const cdXMLReadACL = @"read-acl";
COREDAV_EXPORT NSString * const cdXMLReadCurrentUserPrivilegeSet = @"read-current-user-privilege-set";
COREDAV_EXPORT NSString * const cdXMLRefreshRate = @"refreshrate";
COREDAV_EXPORT NSString * const cdXMLRemove = @"remove";
COREDAV_EXPORT NSString * const cdXMLReport = @"report";
COREDAV_EXPORT NSString * const cdXMLResourceID = @"resource-id";
COREDAV_EXPORT NSString * const cdXMLResourceType = @"resourcetype";
COREDAV_EXPORT NSString * const cdXMLResponse = @"response";
COREDAV_EXPORT NSString * const cdXMLResponseDescription = @"responsedescription";
COREDAV_EXPORT NSString * const cdXMLScheduleCalendarTransp = @"schedule-calendar-transp";
COREDAV_EXPORT NSString * const cdXMLScheduleDefaultCalendarURL = @"schedule-default-calendar-URL";
COREDAV_EXPORT NSString * const cdXMLScheduleInbox = @"schedule-inbox";
COREDAV_EXPORT NSString * const cdXMLScheduleOutbox = @"schedule-outbox";
COREDAV_EXPORT NSString * const cdXMLSelf = @"self";
COREDAV_EXPORT NSString * const cdXMLSet = @"set";
COREDAV_EXPORT NSString * const cdXMLStatus = @"status";
COREDAV_EXPORT NSString * const cdXMLSubscribed = @"subscribed";
COREDAV_EXPORT NSString * const cdXMLSupportedCalendarComponentSet = @"supported-calendar-component-set";
COREDAV_EXPORT NSString * const cdXMLSupportedReport = @"supported-report";
COREDAV_EXPORT NSString * const cdXMLSupportedReportSet = @"supported-report-set";
COREDAV_EXPORT NSString * const cdXMLSyncCollection = @"sync-collection";
COREDAV_EXPORT NSString * const cdXMLSyncLevel = @"sync-level";
COREDAV_EXPORT NSString * const cdXMLSyncToken = @"sync-token";
COREDAV_EXPORT NSString * const cdXMLTimeRange = @"time-range";
COREDAV_EXPORT NSString * const cdXMLTransparent = @"transparent";
COREDAV_EXPORT NSString * const cdXMLUnauthenticated = @"unauthenticated";
COREDAV_EXPORT NSString * const cdXMLUnbind = @"unbind";
COREDAV_EXPORT NSString * const cdXMLUnlock = @"unlock";
COREDAV_EXPORT NSString * const cdXMLValidSyncToken = @"valid-sync-token";
COREDAV_EXPORT NSString * const cdXMLWrite = @"write";
COREDAV_EXPORT NSString * const cdXMLWriteACL = @"write-acl";
COREDAV_EXPORT NSString * const cdXMLWriteContent = @"write-content";
COREDAV_EXPORT NSString * const cdXMLWriteProperties = @"write-properties";
COREDAV_EXPORT NSString * const cdXMLiCalURI = @"http://apple.com/ns/ical/";
COREDAV_EXPORT NSString * const kCDVRedirectReasonKey = @"kCDVRedirectReasonKey";
COREDAV_EXPORT NSString * const kCDVRedirectURLKey = @"kCDVRedirectURLKey";

/* GUESS: functions. Rung 4 shows only that they are on executable pages; signatures and results are unknown. */
#define COREDAV_STUB_FN(fn) COREDAV_EXPORT void *fn(void) { return NULL; }
COREDAV_STUB_FN(CDVAbstractMethod)
COREDAV_STUB_FN(CDVAppleClientInfoString)
COREDAV_STUB_FN(CDVCleanedStringsFromResponseHeaders)
COREDAV_STUB_FN(CDVDefaultUserAgent)
COREDAV_STUB_FN(CDVExtractValuesFromRedirectString)
COREDAV_STUB_FN(CDVHTTPStatusCodeAsStatusString)
COREDAV_STUB_FN(CDVHTTPStatusCodeFromStatusLine)
COREDAV_STUB_FN(CDVInheritedInitializerUsageDisallowed)
COREDAV_STUB_FN(CDVLog)
COREDAV_STUB_FN(CDVPLog)
COREDAV_STUB_FN(CDVRelativeOrderHeaderString)
COREDAV_STUB_FN(CDVRunLoopModesToPerformDelayedSelectorsIn)
COREDAV_STUB_FN(CDVRunLoopModesToPerformDelayedSelectorsInFromRunLoop)
COREDAV_STUB_FN(CDVUnimplemented)
COREDAV_STUB_FN(_CoreDAVSecCopyIdentityFromPersist)
COREDAV_STUB_FN(_CoreDAVSecDeleteIdentityByPersistentRef)
COREDAV_STUB_FN(_CoreDAVSecIdentityCopySSLClientAuthenticationChain)
COREDAV_STUB_FN(_systemVersionDict)
COREDAV_STUB_FN(initializeLibXMLParser)
#undef COREDAV_STUB_FN

/* Rung 4: what the guest probe returned for the codes -1 to 700. GUESS: the exact integer type. */
COREDAV_EXPORT BOOL CDVHTTPStatusCodeRepresentsRedirection(NSInteger code) { return code / 100 == 3; }
COREDAV_EXPORT BOOL CDVHTTPStatusCodeRepresentsClientError(NSInteger code) { return code / 100 == 4; }
COREDAV_EXPORT BOOL CDVHTTPStatusCodeRepresentsServerError(NSInteger code) { return code / 100 == 5; }

/* GUESS: data by the page the probe saw or by the name (see PROVENANCE.md); type and value. */
COREDAV_EXPORT const char * const cdXMLEncoding = "utf-8";
COREDAV_EXPORT const char * const cdXMLVersion = "1.0";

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
COREDAV_FWD_CLASS(CoreDAVNullParser)
COREDAV_FWD_CLASS(CoreDAVOctetStreamParser)
COREDAV_FWD_CLASS(CoreDAVParseRule)
COREDAV_FWD_CLASS(CoreDAVRequestLogger)
COREDAV_FWD_CLASS(CoreDAVSRVResourceRecord)
COREDAV_FWD_CLASS(CoreDAVTask)
COREDAV_FWD_CLASS(CoreDAVTaskGroup)
COREDAV_FWD_CLASS(CoreDAVURLAuthenticationChallengeProxy)
COREDAV_FWD_CLASS(CoreDAVXMLData)
COREDAV_FWD_CLASS(CoreDAVXMLData_Impl)
COREDAV_FWD_CLASS(CoreDAVXMLElementAttribute)
COREDAV_FWD_CLASS(CoreDAVXMLElementGenerator)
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
COREDAV_FWD_CLASS(CoreDAVMkcolResponseItem)
COREDAV_FWD_CLASS(CoreDAVMoveWithFallbackTaskGroup)
COREDAV_FWD_CLASS(CoreDAVMultiGetWithFallbackTaskGroup)
COREDAV_FWD_CLASS(CoreDAVMultiMoveWithFallbackTaskGroup)
COREDAV_FWD_CLASS(CoreDAVMultiPutTask)
COREDAV_FWD_CLASS(CoreDAVMultiStatusItem)
COREDAV_FWD_CLASS(CoreDAVOctetStreamToFileParser)
COREDAV_FWD_CLASS(CoreDAVOptionsTask)
COREDAV_FWD_CLASS(CoreDAVOrderedAction)
COREDAV_FWD_CLASS(CoreDAVPrincipalItem)
COREDAV_FWD_CLASS(CoreDAVPrincipalSearchPropertyItem)
COREDAV_FWD_CLASS(CoreDAVPrincipalSearchPropertySetItem)
COREDAV_FWD_CLASS(CoreDAVPrincipalSearchPropertySetTask)
COREDAV_FWD_CLASS(CoreDAVPropFindItem)
COREDAV_FWD_CLASS(CoreDAVPropStatItem)
COREDAV_FWD_CLASS(CoreDAVPropertyFindBaseTask)
COREDAV_FWD_CLASS(CoreDAVPropertySearchItem)
COREDAV_FWD_CLASS(CoreDAVPropertyUpdateItem)
COREDAV_FWD_CLASS(CoreDAVRecursiveContainerSyncTaskGroup)
COREDAV_FWD_CLASS(CoreDAVRemoveItem)
COREDAV_FWD_CLASS(CoreDAVResourceTypeItem)
COREDAV_FWD_CLASS(CoreDAVResponseItem)
COREDAV_FWD_CLASS(CoreDAVSRVLookupTask)
COREDAV_FWD_CLASS(CoreDAVSetItem)
COREDAV_FWD_CLASS(CoreDAVSupportedReportItem)
COREDAV_FWD_CLASS(CoreDAVSupportedReportSetItem)
COREDAV_FWD_CLASS(CoreDAVUpdateACLTaskGroup)
COREDAV_FWD_CLASS(CoreDAVValidatePrincipalsTaskGroup)
COREDAV_FWD_CLASS(CoreDAVXMLParser)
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
COREDAV_FWD_CLASS(CoreDAVMkcolTask)
COREDAV_FWD_CLASS(CoreDAVMoveTask)
COREDAV_FWD_CLASS(CoreDAVPostOrPutTask)
COREDAV_FWD_CLASS(CoreDAVPrincipalPropertySearchTask)
COREDAV_FWD_CLASS(CoreDAVPropFindTask)
COREDAV_FWD_CLASS(CoreDAVPropPatchTask)
COREDAV_FWD_CLASS(CoreDAVSyncReportItem)
COREDAV_FWD_CLASS(CoreDAVSyncReportTask)
COREDAV_FWD_CLASS(CoreDAVPostTask)
COREDAV_FWD_CLASS(CoreDAVPutTask)
COREDAV_FWD_CLASS(CoreDAVPutStreamTask)

#undef COREDAV_FWD_CLASS
