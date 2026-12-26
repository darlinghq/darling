// CFLAGS: -fobjc-arc -framework Foundation -framework CloudKit
/* The names CloudKit gives to values in its descriptions, as observed on macOS 26.7.3. */
#import <CloudKit/CloudKit.h>
#include <stdio.h>

NSString *CKContainerEnvironmentString(NSInteger), *CKDatabaseScopeString(NSInteger), *CKStringForDiscretionaryNetworkBehavior(NSInteger);
NSString *CKStringForNetworkServiceType(NSInteger), *CKStringForTransferSize(NSInteger), *CKStringForXPCActivityState(NSInteger);
NSString *CKStringFromAccountChangeType(NSInteger), *CKStringFromAccountStatus(NSInteger), *CKStringFromApplicationPermissionStatus(NSInteger);
NSString *CKStringFromCKMMCSEncryptionSupport(NSInteger), *CKStringFromParticipantAcceptanceStatus(NSInteger);
NSString *CKStringFromParticipantInvitationTokenStatus(NSInteger), *CKStringFromParticipantPermission(NSInteger), *CKStringFromParticipantRole(NSInteger);
NSString *CKStringFromPartition(NSInteger), *CKStringFromServerEnvironment(NSInteger), *CKStringFromShareParticipantVisibility(NSInteger);
NSString *CKStringFromCapabilities(NSUInteger), *CKStringFromDeviceToDeviceEncryptionStatus(NSUInteger), *CKStringForQOS(NSQualityOfService);

static int failures;

// The names of the values from first on, separated by semicolons.
static void compare(const char *function, NSString *(*name)(NSInteger), NSInteger first, NSString *expected)
{
	NSMutableArray *names = [NSMutableArray array];
	for (NSUInteger i = 0; i < [expected componentsSeparatedByString:@";"].count; i++) [names addObject:name(first + i) ?: @"nil"];
	NSString *got = [names componentsJoinedByString:@";"];
	BOOL ok = [got isEqualToString:expected];
	printf("%s %s\n", ok ? "PASS" : "FAIL", function);
	if (!ok) printf("     got      %s\n     expected %s\n", got.UTF8String, expected.UTF8String);
	failures += !ok;
}
#define CHECK(function, first, expected) compare(#function, (NSString *(*)(NSInteger))function, first, expected)

int main(void)
{
	@autoreleasepool {
		CHECK(CKContainerEnvironmentString, -1, @"UNKNOWN ENVIRONMENT;UNKNOWN ENVIRONMENT;Production;Sandbox;UNKNOWN ENVIRONMENT");
		CHECK(CKDatabaseScopeString, -1, @"INVALID_SCOPE;UNKNOWN_SCOPE;Public;Private;Shared;Organization;INVALID_SCOPE");
		CHECK(CKStringForDiscretionaryNetworkBehavior, -1, @"Unknown;Non-Disc;Infers Disc;Disc;Unknown");
		CHECK(CKStringForNetworkServiceType, -1, @"Unknown;Default;VOIP;Video;Background;Voice;Background System;Responsive Data;OAM;AVStreaming;ResponsiveAV;Network Control;Call Signaling;Unknown");
		CHECK(CKStringForTransferSize, -1, @"Unknown;Unknown;Kilobytes;Megabytes;10s of Megabytes;100s of Megabytes;Gigabytes;10s of Gigabytes;100s of Gigabytes;Unknown");
		CHECK(CKStringForXPCActivityState, -1, @"Unknown;Check-In;Wait;Run;Defer;Continue;Done;Unknown");
		CHECK(CKStringFromAccountChangeType, -1, @"Unknown;Unknown;Added;Modified;Deleted;SaveFailed;WarmingUp;Unknown");
		CHECK(CKStringFromAccountStatus, -1, @"Unknown status;Could not determine;Available;Restricted;No account;Temporarily Unavailable;Unknown status");
		CHECK(CKStringFromApplicationPermissionStatus, -1, @"Unknown status;Initial state;Could not complete;Denied;Granted;Unknown status");
		CHECK(CKStringFromCKMMCSEncryptionSupport, -1, @"unknown;unknown;v1;v2;v1-and-v2;unknown");
		CHECK(CKStringFromParticipantAcceptanceStatus, -1, @"Removed;Unknown;Pending;Accepted;Removed;Unsubscribed;Removed");
		CHECK(CKStringFromParticipantInvitationTokenStatus, -1, @"Unknown;Unknown;Healthy;Expired;NeedsNewToken;Unknown");
		CHECK(CKStringFromParticipantPermission, -1, @"unknown;unknown;none;readOnly;readWrite;unknown");
		CHECK(CKStringFromParticipantRole, -1, @"unknown -1;unknown;owner;administrator;user;public user;unknown 5");
		CHECK(CKStringFromPartition, -1, @"Unknown Partition Type;Unknown Partition Type;Prod;Carry;Unknown Partition Type");
		CHECK(CKStringFromServerEnvironment, -1, @"Unknown;Production;iCloud1;iCloud2;iCloud3;Unknown");
		CHECK(CKStringFromShareParticipantVisibility, -1, @"Unknown;Default;ReadOnlyParticipantsSeeSelfAndOwner;AllParticipantsSeeSelfAndOwner;OwnerSeesSelfAndParticipantsSeeSelfAndOwner;Unknown");
		CHECK(CKStringFromCapabilities, -1, @"(Atomic,Sync,Share,Zone-Wide Sharing);(none);(Sync);(Atomic);(Atomic,Sync);(Share);(Sync,Share);(Atomic,Share);(Atomic,Sync,Share);(Zone-Wide Sharing)");
		CHECK(CKStringFromDeviceToDeviceEncryptionStatus, -1, @"(account|device);(none);(account);(device);(account|device);();(account)");
		CHECK(CKStringForQOS, -1, @"Default;Unknown (0)");
		CHECK(CKStringForQOS, 9, @"Background;Unknown (10)");
		CHECK(CKStringForQOS, 17, @"Utility;Unknown (18)");
		CHECK(CKStringForQOS, 25, @"UserInitiated;Unknown (26)");
		CHECK(CKStringForQOS, 33, @"UserInteractive;Unknown (34)");
	}
	printf("%d failures\n", failures);
	return failures != 0;
}
