/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/


#include <CloudKit/CloudKit.h>
#include <stdlib.h>
#include <stdio.h>
#include <errno.h>
#include <signal.h>
#include <sys/sysctl.h>
#include <CoreFoundation/CFPriv.h>

static int verbose = 0;

__attribute__((constructor))
static void initme(void) {
    verbose = getenv("STUB_VERBOSE") != NULL;
}

static NSString *systemVersionValue(CFStringRef key)
{
    NSDictionary *version = CFBridgingRelease(_CFCopySystemVersionDictionary());
    return version[(__bridge NSString *)key];
}

// The name of a value that counts up from 0, and the name for all other values.
#define CK_NAME(value, other, ...) ({ \
    static NSString *const names[] = {__VA_ARGS__}; \
    (NSUInteger)(value) < sizeof(names) / sizeof(*names) ? names[value] : (other); \
})

// The names of the bits that are set, in this order. Only the exact value 0 is "none".
static NSString *namesOfBits(NSUInteger value, NSString *separator, NSArray<NSNumber *> *bits, NSArray<NSString *> *names)
{
    if (value == 0) return @"(none)";
    NSMutableArray<NSString *> *set = [NSMutableArray array];
    for (NSUInteger i = 0; i < bits.count; i++)
        if (value & bits[i].unsignedIntegerValue) [set addObject:names[i]];
    return [NSString stringWithFormat:@"(%@)", [set componentsJoinedByString:separator]];
}

void* CKAbsoluteHostTime(void)
{
    if (verbose) puts("STUB: CKAbsoluteHostTime called");
    return NULL;
}

NSSet<Class> *CKAcceptablePredicateValueClasses(void)
{
    static NSSet<Class> *classes;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        classes = [CKAcceptableValueClasses() setByAddingObjectsFromArray:@[[CKRecord class], [CKRecordID class], [NSPredicate class]]];
    });
    return classes;
}

NSSet<Class> *CKAcceptableValueClasses(void)
{
    static NSSet<Class> *classes;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        classes = [NSSet setWithObjects:[NSString class], [NSNumber class], [NSData class], [NSDate class], [NSArray class],
                   [CLLocation class], [CKReference class], [CKAsset class], [CKStreamingAsset class], [CKPackage class],
                   [CKEncryptedString class], [CKEncryptedLongLong class], [CKEncryptedDouble class], [CKEncryptedData class],
                   [CKEncryptedDate class], [CKEncryptedLocation class], [CKEncryptedReference class],
                   [CKEncryptedStringArray class], [CKEncryptedLongLongArray class], [CKEncryptedDoubleArray class],
                   [CKEncryptedDateArray class], [CKEncryptedLocationArray class], [CKEncryptedEmptyArray class], nil];
    });
    return classes;
}

void* CKAllClientEntitlementKeys(void)
{
    if (verbose) puts("STUB: CKAllClientEntitlementKeys called");
    return NULL;
}

void* CKAppIdentifierFromTeamAppTuple(void)
{
    if (verbose) puts("STUB: CKAppIdentifierFromTeamAppTuple called");
    return NULL;
}

void* CKAutoBugCaptureReasonToString(void)
{
    if (verbose) puts("STUB: CKAutoBugCaptureReasonToString called");
    return NULL;
}

BOOL CKBoolFromCKTernary(NSInteger ternary)
{
    // Any other value, such as the one for "not set", ends the process on macOS too.
    if (ternary != 0 && ternary != 1) abort();
    return ternary == 1;
}

NSString *CKBuildVersion(void)
{
    return systemVersionValue(_kCFSystemVersionBuildVersionKey);
}

void* CKCFArrayForEach(void)
{
    if (verbose) puts("STUB: CKCFArrayForEach called");
    return NULL;
}

void* CKCFDictionaryForEach(void)
{
    if (verbose) puts("STUB: CKCFDictionaryForEach called");
    return NULL;
}

BOOL CKCanRetryForError(NSError *error)
{
    if (![error.domain isEqualToString:CKErrorDomain]) return NO;
    switch (error.code) {
    case CKErrorNetworkUnavailable:
    case CKErrorNetworkFailure:
    case CKErrorBadContainer:
    case CKErrorServiceUnavailable:
    case CKErrorRequestRateLimited:
    case CKErrorNotAuthenticated:
    case CKErrorOperationCancelled:
    case CKErrorZoneBusy:
    case CKErrorQuotaExceeded:
    case 115: // a private code
        return YES;
    default:
        return NO;
    }
}

int CKContainerEnvironmentFromString(NSString *name)
{
    // 1 is production, also for nil; everything else is the sandbox.
    return [name caseInsensitiveCompare:@"production"] == NSOrderedSame ? 1 : 2;
}

NSString *CKContainerEnvironmentString(NSInteger environment)
{
    return CK_NAME(environment, @"UNKNOWN ENVIRONMENT", @"UNKNOWN ENVIRONMENT", @"Production", @"Sandbox");
}

void* CKContainerIdentifierIsAppleInternal(void)
{
    if (verbose) puts("STUB: CKContainerIdentifierIsAppleInternal called");
    return NULL;
}

void* CKCreateDirectoryAtPath(void)
{
    if (verbose) puts("STUB: CKCreateDirectoryAtPath called");
    return NULL;
}

void* CKCreateDirectoryAtPathWithAttributes(void)
{
    if (verbose) puts("STUB: CKCreateDirectoryAtPathWithAttributes called");
    return NULL;
}

NSString *CKCreateGUID(void)
{
    return [[NSUUID UUID] UUIDString];
}

void* CKCurrentProcessIsDaemon(void)
{
    if (verbose) puts("STUB: CKCurrentProcessIsDaemon called");
    return NULL;
}

BOOL CKCurrentQueueIsMainQueue(void)
{
    // True on the main queue and on queues that target it, not for other queues that borrow the main thread.
    static char key;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ dispatch_queue_set_specific(dispatch_get_main_queue(), &key, &key, NULL); });
    return dispatch_get_specific(&key) != NULL;
}

NSQualityOfService CKCurrentQueueQualityOfService(void)
{
    // The same as the thread's on macOS 26.7.3, also inside dispatch_sync.
    return CKCurrentThreadQualityOfService();
}

NSQualityOfService CKCurrentThreadQualityOfService(void)
{
    return CKNSQualityOfServiceFromQoSClass(qos_class_self());
}

void* CKDPDateReadFrom(void)
{
    if (verbose) puts("STUB: CKDPDateReadFrom called");
    return NULL;
}

void* CKDPIdentifierReadFrom(void)
{
    if (verbose) puts("STUB: CKDPIdentifierReadFrom called");
    return NULL;
}

void* CKDPLocationCoordinateReadFrom(void)
{
    if (verbose) puts("STUB: CKDPLocationCoordinateReadFrom called");
    return NULL;
}

void* CKDPRecordFieldValueEncryptedValueReadFrom(void)
{
    if (verbose) puts("STUB: CKDPRecordFieldValueEncryptedValueReadFrom called");
    return NULL;
}

void* CKDPRecordIdentifierReadFrom(void)
{
    if (verbose) puts("STUB: CKDPRecordIdentifierReadFrom called");
    return NULL;
}

void* CKDPRecordReferenceReadFrom(void)
{
    if (verbose) puts("STUB: CKDPRecordReferenceReadFrom called");
    return NULL;
}

void* CKDPRecordZoneIdentifierReadFrom(void)
{
    if (verbose) puts("STUB: CKDPRecordZoneIdentifierReadFrom called");
    return NULL;
}

CKDatabaseScope CKDatabaseScopeFromString(NSString *name)
{
    // nil compares equal, so it gives the first one, as on macOS.
    if ([name caseInsensitiveCompare:@"public"] == NSOrderedSame) return CKDatabaseScopePublic;
    if ([name caseInsensitiveCompare:@"private"] == NSOrderedSame) return CKDatabaseScopePrivate;
    if ([name caseInsensitiveCompare:@"shared"] == NSOrderedSame) return CKDatabaseScopeShared;
    if ([name caseInsensitiveCompare:@"organization"] == NSOrderedSame) return 4;
    return 0;
}

NSString *CKDatabaseScopeString(NSInteger scope)
{
    return CK_NAME(scope, @"INVALID_SCOPE", @"UNKNOWN_SCOPE", @"Public", @"Private", @"Shared", @"Organization");
}

void* CKDatasAreBothNilOrEqual(void)
{
    if (verbose) puts("STUB: CKDatasAreBothNilOrEqual called");
    return NULL;
}

void* CKDeviceID(void)
{
    if (verbose) puts("STUB: CKDeviceID called");
    return NULL;
}

void* CKEarliestStartDateAfterError(void)
{
    if (verbose) puts("STUB: CKEarliestStartDateAfterError called");
    return NULL;
}

void* CKErrorChainFromError(void)
{
    if (verbose) puts("STUB: CKErrorChainFromError called");
    return NULL;
}

void* CKErrorChainStringFromError(void)
{
    if (verbose) puts("STUB: CKErrorChainStringFromError called");
    return NULL;
}

void* CKErrorCodeForInternalErrorCode(void)
{
    if (verbose) puts("STUB: CKErrorCodeForInternalErrorCode called");
    return NULL;
}

CKErrorCode CKErrorCodeForNSURLErrorCode(NSInteger code)
{
    switch (code) {
    case NSURLErrorCannotFindHost:
    case NSURLErrorCannotConnectToHost:
    case NSURLErrorDNSLookupFailed:
    case NSURLErrorNotConnectedToInternet:
    case NSURLErrorInternationalRoamingOff:
    case NSURLErrorDataNotAllowed:
    case NSURLErrorCannotLoadFromNetwork:
        return CKErrorNetworkUnavailable;
    default:
        return CKErrorNetworkFailure;
    }
}

BOOL CKErrorIsCode(NSError *error, CKErrorCode code)
{
    return [error.domain isEqualToString:CKErrorDomain] && error.code == code;
}

void* CKFetchAPSEnvironmentFromServerOrEntitlements(void)
{
    if (verbose) puts("STUB: CKFetchAPSEnvironmentFromServerOrEntitlements called");
    return NULL;
}

void* CKGetCurrentActivities(void)
{
    if (verbose) puts("STUB: CKGetCurrentActivities called");
    return NULL;
}

void* CKGetGlobalQueue(void)
{
    if (verbose) puts("STUB: CKGetGlobalQueue called");
    return NULL;
}

NSString *CKGetHomeDir(void)
{
    return NSHomeDirectory();
}

NSString *CKGetHomeDirRealPath(void)
{
    return CKGetRealPath(CKGetHomeDir());
}

NSString *CKGetRealPath(NSString *path)
{
    // macOS crashes when nothing exists at the path.
    char *resolved = path != nil ? realpath(path.fileSystemRepresentation, NULL) : NULL;
    if (resolved == NULL) return nil;
    NSString *result = [NSFileManager.defaultManager stringWithFileSystemRepresentation:resolved length:strlen(resolved)];
    free(resolved);
    return result;
}

void* CKHexCharFromBytes(void)
{
    if (verbose) puts("STUB: CKHexCharFromBytes called");
    return NULL;
}

void* CKIndexedArrayKey(void)
{
    if (verbose) puts("STUB: CKIndexedArrayKey called");
    return NULL;
}

void* CKIsPCSError(void)
{
    if (verbose) puts("STUB: CKIsPCSError called");
    return NULL;
}

void* CKIsRunningInCloudD(void)
{
    if (verbose) puts("STUB: CKIsRunningInCloudD called");
    return NULL;
}

void* CKIsRunningInTestHost(void)
{
    if (verbose) puts("STUB: CKIsRunningInTestHost called");
    return NULL;
}

void* CKIsValidOperationForScope(void)
{
    if (verbose) puts("STUB: CKIsValidOperationForScope called");
    return NULL;
}

void* CKLinkCheck0fd6bdf95f2efb6e65813fd4cd0f5d9af656d08a(void)
{
    if (verbose) puts("STUB: CKLinkCheck0fd6bdf95f2efb6e65813fd4cd0f5d9af656d08a called");
    return NULL;
}

void* CKLinkCheck5dbf91c3fd1d871f0bcfe60afeb451e3e708d350(void)
{
    if (verbose) puts("STUB: CKLinkCheck5dbf91c3fd1d871f0bcfe60afeb451e3e708d350 called");
    return NULL;
}

void* CKLinkCheck908c3403f5370f9fc0f790c790ce4de0669132c0(void)
{
    if (verbose) puts("STUB: CKLinkCheck908c3403f5370f9fc0f790c790ce4de0669132c0 called");
    return NULL;
}

void* CKLinkCheck92e3e8f8ec1a906754afb22d87eb36301b4f6760(void)
{
    if (verbose) puts("STUB: CKLinkCheck92e3e8f8ec1a906754afb22d87eb36301b4f6760 called");
    return NULL;
}

void* CKMainBundleIsAppleExecutable(void)
{
    if (verbose) puts("STUB: CKMainBundleIsAppleExecutable called");
    return NULL;
}

void* CKNSIndexSet_enumerateInverseRangesInRange_options_usingBlock(void)
{
    if (verbose) puts("STUB: CKNSIndexSet_enumerateInverseRangesInRange_options_usingBlock called");
    return NULL;
}

void* CKNSIndexSet_indexSetWithInverseIndexSet(void)
{
    if (verbose) puts("STUB: CKNSIndexSet_indexSetWithInverseIndexSet called");
    return NULL;
}

NSQualityOfService CKNSQualityOfServiceFromQoSClass(qos_class_t qos)
{
    switch (qos) {
    case QOS_CLASS_BACKGROUND: return NSQualityOfServiceBackground;
    case QOS_CLASS_UTILITY: return NSQualityOfServiceUtility;
    case QOS_CLASS_USER_INITIATED: return NSQualityOfServiceUserInitiated;
    case QOS_CLASS_USER_INTERACTIVE: return NSQualityOfServiceUserInteractive;
    default: return NSQualityOfServiceDefault;
    }
}

BOOL CKObjectsAreBothNilOrEqual(id first, id second)
{
    return first == second || [first isEqual:second];
}

CKOperationGroupTransferSize CKOperationGroupTransferSizeForBytes(uint64_t bytes)
{
    static const uint64_t limits[] = {1ull << 20, 10ull << 20, 100ull << 20, 1ull << 30, 10ull << 30, 100ull << 30};
    NSInteger size = CKOperationGroupTransferSizeKilobytes;
    for (size_t i = 0; i < sizeof(limits) / sizeof(*limits) && bytes >= limits[i]; i++) size++;
    return size;
}

void* CKOperationLoggableProgressArguments(void)
{
    if (verbose) puts("STUB: CKOperationLoggableProgressArguments called");
    return NULL;
}

void* CKOperationProgressCallbackClasses(void)
{
    if (verbose) puts("STUB: CKOperationProgressCallbackClasses called");
    return NULL;
}

BOOL CKPIDIsStillAlive(pid_t pid)
{
    return kill(pid, 0) == 0 || errno == EPERM;
}

void* CKProcessIndexedArrayKey(void)
{
    if (verbose) puts("STUB: CKProcessIndexedArrayKey called");
    return NULL;
}

NSString *CKProductName(void)
{
    return systemVersionValue(_kCFSystemVersionProductNameKey);
}

NSString *CKProductType(void)
{
    char model[256];
    size_t size = sizeof(model);
    return sysctlbyname("hw.model", model, &size, NULL, 0) == 0 ? @(model) : nil;
}

NSString *CKProductVersion(void)
{
    return systemVersionValue(_kCFSystemVersionProductVersionKey);
}

qos_class_t CKQoSClassFromNSQualityOfService(NSQualityOfService qos)
{
    switch (qos) {
    case NSQualityOfServiceBackground: return QOS_CLASS_BACKGROUND;
    case NSQualityOfServiceUtility: return QOS_CLASS_UTILITY;
    case NSQualityOfServiceUserInitiated: return QOS_CLASS_USER_INITIATED;
    case NSQualityOfServiceUserInteractive: return QOS_CLASS_USER_INTERACTIVE;
    default: return QOS_CLASS_UNSPECIFIED;
    }
}

BOOL CKQoSIsBackground(qos_class_t qosClass)
{
    return qosClass == QOS_CLASS_BACKGROUND || qosClass == QOS_CLASS_UTILITY;
}

int CKQualityOfServiceOrdering(NSQualityOfService qos)
{
    switch (qos) {
    case NSQualityOfServiceBackground: return 0;
    case NSQualityOfServiceUtility: return 1;
    case NSQualityOfServiceDefault: return 2;
    case NSQualityOfServiceUserInitiated: return 3;
    case NSQualityOfServiceUserInteractive: return 4;
    }
    return -1;
}

NSTimeInterval CKRetryAfterSecondsForError(NSError *error)
{
    if (![error.domain isEqualToString:CKErrorDomain]) return 0;
    if (error.code != CKErrorPartialFailure) return [error.userInfo[CKErrorRetryAfterKey] doubleValue];
    // The shortest delay among the items that have one; the partial failure's own does not count.
    NSNumber *shortest = nil;
    for (NSError *itemError in [error.userInfo[CKPartialErrorsByItemIDKey] allValues]) {
        NSNumber *delay = itemError.userInfo[CKErrorRetryAfterKey];
        if (delay != nil && (shortest == nil || delay.doubleValue < shortest.doubleValue)) shortest = delay;
    }
    return shortest.doubleValue;
}

void* CKSDKVersion(void)
{
    if (verbose) puts("STUB: CKSDKVersion called");
    return NULL;
}

NSArray<NSString *> *CKSQLiteJournalSuffixes(void)
{
    return @[@"-journal", @"-wal", @"-shm"];
}

int CKServerEnvironmentFromString(NSString *name)
{
    for (NSInteger environment = 1; environment <= 3; environment++)
        if ([CKStringFromServerEnvironment(environment) caseInsensitiveCompare:name ?: @""] == NSOrderedSame) return environment;
    return 0;
}

void* CKShareURLSlugForiWorkShareTitle(void)
{
    if (verbose) puts("STUB: CKShareURLSlugForiWorkShareTitle called");
    return NULL;
}

void* CKSharingContainerSlugForContainerID(void)
{
    if (verbose) puts("STUB: CKSharingContainerSlugForContainerID called");
    return NULL;
}

NSString *CKShortRandomID(void)
{
    uint64_t value;
    arc4random_buf(&value, sizeof(value));
    return [NSString stringWithFormat:@"%016llX", value];
}

BOOL CKShouldUseNewPredicateValidation(void)
{
    return YES;
}

void* CKShouldWrapErrorFetchingRecords(void)
{
    if (verbose) puts("STUB: CKShouldWrapErrorFetchingRecords called");
    return NULL;
}

NSString *CKStringForDiscretionaryNetworkBehavior(NSInteger behavior)
{
    return CK_NAME(behavior, @"Unknown", @"Non-Disc", @"Infers Disc", @"Disc");
}

NSString *CKStringForNetworkServiceType(NSInteger type)
{
    return CK_NAME(type, @"Unknown",
                   @"Default", @"VOIP", @"Video", @"Background", @"Voice", @"Background System", @"Responsive Data", @"OAM", @"AVStreaming", @"ResponsiveAV", @"Network Control", @"Call Signaling");
}

NSString *CKStringForQOS(NSQualityOfService qos)
{
    switch (qos) {
    case NSQualityOfServiceBackground: return @"Background";
    case NSQualityOfServiceUtility: return @"Utility";
    case NSQualityOfServiceDefault: return @"Default";
    case NSQualityOfServiceUserInitiated: return @"UserInitiated";
    case NSQualityOfServiceUserInteractive: return @"UserInteractive";
    }
    return [NSString stringWithFormat:@"Unknown (%ld)", (long)qos];
}

NSString *CKStringForTransferSize(NSInteger size)
{
    return CK_NAME(size, @"Unknown",
                   @"Unknown", @"Kilobytes", @"Megabytes", @"10s of Megabytes", @"100s of Megabytes", @"Gigabytes", @"10s of Gigabytes", @"100s of Gigabytes");
}

NSString *CKStringForXPCActivityState(NSInteger state)
{
    return CK_NAME(state, @"Unknown", @"Check-In", @"Wait", @"Run", @"Defer", @"Continue", @"Done");
}

NSString *CKStringFromAccountChangeType(NSInteger type)
{
    return CK_NAME(type, @"Unknown", @"Unknown", @"Added", @"Modified", @"Deleted", @"SaveFailed", @"WarmingUp");
}

NSString *CKStringFromAccountStatus(NSInteger status)
{
    return CK_NAME(status, @"Unknown status",
                   @"Could not determine", @"Available", @"Restricted", @"No account", @"Temporarily Unavailable");
}

NSString *CKStringFromApplicationPermissionStatus(NSInteger status)
{
    return CK_NAME(status, @"Unknown status", @"Initial state", @"Could not complete", @"Denied", @"Granted");
}

NSString *CKStringFromCKMMCSEncryptionSupport(NSInteger support)
{
    return CK_NAME(support, @"unknown", @"unknown", @"v1", @"v2", @"v1-and-v2");
}

NSString *CKStringFromCapabilities(NSUInteger capabilities)
{
    return namesOfBits(capabilities, @",", @[@2, @1, @4, @8], @[@"Atomic", @"Sync", @"Share", @"Zone-Wide Sharing"]);
}

NSString *CKStringFromDeviceToDeviceEncryptionStatus(NSUInteger status)
{
    return namesOfBits(status, @"|", @[@1, @2], @[@"account", @"device"]);
}

NSString *CKStringFromParticipantAcceptanceStatus(NSInteger status)
{
    return CK_NAME(status, @"Removed", @"Unknown", @"Pending", @"Accepted", @"Removed", @"Unsubscribed");
}

NSString *CKStringFromParticipantInvitationTokenStatus(NSInteger status)
{
    return CK_NAME(status, @"Unknown", @"Unknown", @"Healthy", @"Expired", @"NeedsNewToken");
}

NSString *CKStringFromParticipantPermission(NSInteger permission)
{
    return CK_NAME(permission, @"unknown", @"unknown", @"none", @"readOnly", @"readWrite");
}

NSString *CKStringFromParticipantRole(NSInteger role)
{
    return CK_NAME(role, ([NSString stringWithFormat:@"unknown %ld", (long)role]), @"unknown", @"owner", @"administrator", @"user", @"public user");
}

NSString *CKStringFromPartition(NSInteger partition)
{
    return CK_NAME(partition, @"Unknown Partition Type", @"Unknown Partition Type", @"Prod", @"Carry");
}

NSString *CKStringFromServerEnvironment(NSInteger environment)
{
    return CK_NAME(environment, @"Unknown", @"Production", @"iCloud1", @"iCloud2", @"iCloud3");
}

NSString *CKStringFromShareParticipantVisibility(NSInteger visibility)
{
    return CK_NAME(visibility, @"Unknown",
                   @"Default", @"ReadOnlyParticipantsSeeSelfAndOwner", @"AllParticipantsSeeSelfAndOwner", @"OwnerSeesSelfAndParticipantsSeeSelfAndOwner");
}

void* CKStringWithArray(void)
{
    if (verbose) puts("STUB: CKStringWithArray called");
    return NULL;
}

void* CKStringWithBytes(void)
{
    if (verbose) puts("STUB: CKStringWithBytes called");
    return NULL;
}

void* CKStringWithData(void)
{
    if (verbose) puts("STUB: CKStringWithData called");
    return NULL;
}

void* CKStringWithDate(void)
{
    if (verbose) puts("STUB: CKStringWithDate called");
    return NULL;
}

void* CKStringWithDictionary(void)
{
    if (verbose) puts("STUB: CKStringWithDictionary called");
    return NULL;
}

void* CKStringWithLimitedArray(void)
{
    if (verbose) puts("STUB: CKStringWithLimitedArray called");
    return NULL;
}

void* CKStringWithNibbles(void)
{
    if (verbose) puts("STUB: CKStringWithNibbles called");
    return NULL;
}

void* CKStringWithObject(void)
{
    if (verbose) puts("STUB: CKStringWithObject called");
    return NULL;
}

void* CKStringWithSet(void)
{
    if (verbose) puts("STUB: CKStringWithSet called");
    return NULL;
}

void* CKStringsAreBothNilOrEqual(void)
{
    if (verbose) puts("STUB: CKStringsAreBothNilOrEqual called");
    return NULL;
}

void* CKSyncEngineRecordModificationTypeOpposite(void)
{
    if (verbose) puts("STUB: CKSyncEngineRecordModificationTypeOpposite called");
    return NULL;
}

void* CKTabIndentAtDepth(void)
{
    if (verbose) puts("STUB: CKTabIndentAtDepth called");
    return NULL;
}

void* CKTernaryFromBOOL(void)
{
    if (verbose) puts("STUB: CKTernaryFromBOOL called");
    return NULL;
}

void* CKTopLevelUnderlyingErrorCodes(void)
{
    if (verbose) puts("STUB: CKTopLevelUnderlyingErrorCodes called");
    return NULL;
}

void* CKTriggerAutoBugCaptureWithFormatSignature(void)
{
    if (verbose) puts("STUB: CKTriggerAutoBugCaptureWithFormatSignature called");
    return NULL;
}

void* CKTriggerClientSideAutoBugCaptureWithFormatSignature(void)
{
    if (verbose) puts("STUB: CKTriggerClientSideAutoBugCaptureWithFormatSignature called");
    return NULL;
}

void* CKValidSharingURLHostnames(void)
{
    if (verbose) puts("STUB: CKValidSharingURLHostnames called");
    return NULL;
}

void* CKValidateIndexedArrayKeys(void)
{
    if (verbose) puts("STUB: CKValidateIndexedArrayKeys called");
    return NULL;
}

void* CKValidateKeyName(void)
{
    if (verbose) puts("STUB: CKValidateKeyName called");
    return NULL;
}

void* CKValidateRecordArrayValue(void)
{
    if (verbose) puts("STUB: CKValidateRecordArrayValue called");
    return NULL;
}

void* CKValueIsAcceptableClass(void)
{
    if (verbose) puts("STUB: CKValueIsAcceptableClass called");
    return NULL;
}

BOOL CKValueIsAcceptablePredicateClass(id value)
{
    for (Class cls in CKAcceptablePredicateValueClasses()) {
        if ([value isKindOfClass:cls]) return YES;
    }
    return NO;
}

void* CKWarnForIncorrectServiceIdentity(void)
{
    if (verbose) puts("STUB: CKWarnForIncorrectServiceIdentity called");
    return NULL;
}

void* CKWarnForInvalidApplicationIdentifier(void)
{
    if (verbose) puts("STUB: CKWarnForInvalidApplicationIdentifier called");
    return NULL;
}

void* CKWeakLinkClass(void)
{
    if (verbose) puts("STUB: CKWeakLinkClass called");
    return NULL;
}

void* CKWeakLinkSymbol(void)
{
    if (verbose) puts("STUB: CKWeakLinkSymbol called");
    return NULL;
}

void* CKXPCSuitableError(void)
{
    if (verbose) puts("STUB: CKXPCSuitableError called");
    return NULL;
}

void* NSTimeIntervalToClosestXPCActivityInterval(void)
{
    if (verbose) puts("STUB: NSTimeIntervalToClosestXPCActivityInterval called");
    return NULL;
}

void* _CKCheckArgument(void)
{
    if (verbose) puts("STUB: _CKCheckArgument called");
    return NULL;
}

void* _CKSimulateCrash(void)
{
    if (verbose) puts("STUB: _CKSimulateCrash called");
    return NULL;
}

void* ck_call_or_dispatch_async_if_not_key(void)
{
    if (verbose) puts("STUB: ck_call_or_dispatch_async_if_not_key called");
    return NULL;
}

void* ck_call_or_dispatch_sync_if_not_key(void)
{
    if (verbose) puts("STUB: ck_call_or_dispatch_sync_if_not_key called");
    return NULL;
}

void* ck_log_asl_level_to_type(void)
{
    if (verbose) puts("STUB: ck_log_asl_level_to_type called");
    return NULL;
}

void* ck_log_facilities_initailize_static(void)
{
    if (verbose) puts("STUB: ck_log_facilities_initailize_static called");
    return NULL;
}

void* ck_log_get_asl_level(void)
{
    if (verbose) puts("STUB: ck_log_get_asl_level called");
    return NULL;
}

void* mmapFileAtPath(void)
{
    if (verbose) puts("STUB: mmapFileAtPath called");
    return NULL;
}

void* mmapFileDescriptor(void)
{
    if (verbose) puts("STUB: mmapFileDescriptor called");
    return NULL;
}

void* setCKIsRunningInCloudD(void)
{
    if (verbose) puts("STUB: setCKIsRunningInCloudD called");
    return NULL;
}

void* setCKIsRunningInTestHost(void)
{
    if (verbose) puts("STUB: setCKIsRunningInTestHost called");
    return NULL;
}

void* stringForCKErrorCode(void)
{
    if (verbose) puts("STUB: stringForCKErrorCode called");
    return NULL;
}
