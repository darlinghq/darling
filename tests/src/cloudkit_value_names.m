// CFLAGS: -fobjc-arc -framework Foundation -framework CloudKit
/* Values with a public constant are named after it, others by their number. The words are Darling's own. */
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
		CHECK(CKContainerEnvironmentString, -1, @"container environment -1;Unknown;Production;Development;container environment 3");
		CHECK(CKDatabaseScopeString, -1, @"database scope -1;Unknown;Public;Private;Shared;database scope 4");
		CHECK(CKStringForTransferSize, -1, @"transfer size -1;transfer size 0");
		CHECK(CKStringForNetworkServiceType, 0, @"network service type 0");
		CHECK(CKStringForDiscretionaryNetworkBehavior, 1, @"discretionary network behavior 1");
		CHECK(CKStringForXPCActivityState, 1, @"activity state 1");
		CHECK(CKStringFromAccountChangeType, 1, @"account change 1");
		CHECK(CKStringFromCKMMCSEncryptionSupport, 1, @"encryption support 1");
		CHECK(CKStringFromParticipantInvitationTokenStatus, 1, @"invitation token status 1");
		CHECK(CKStringFromPartition, 1, @"partition 1");
		CHECK(CKStringFromShareParticipantVisibility, 1, @"participant visibility 1");
		CHECK(CKStringFromAccountStatus, -1, @"account status -1;CouldNotDetermine;Available;Restricted;NoAccount;TemporarilyUnavailable;account status 5");
		CHECK(CKStringFromApplicationPermissionStatus, -1, @"permission status -1;InitialState;CouldNotComplete;Denied;Granted;permission status 4");
		CHECK(CKStringFromParticipantAcceptanceStatus, -1, @"acceptance status -1;Unknown;Pending;Accepted;Removed;acceptance status 4");
		CHECK(CKStringFromParticipantPermission, -1, @"permission -1;Unknown;None;ReadOnly;ReadWrite;permission 4");
		CHECK(CKStringFromParticipantRole, 0, @"Unknown;Owner;role 2;PrivateUser;PublicUser;role 5");
		CHECK(CKStringFromServerEnvironment, 0, @"Production;server environment 1");
		CHECK(CKStringFromCapabilities, 0, @"capabilities 0x0;capabilities 0x1");
		CHECK(CKStringFromDeviceToDeviceEncryptionStatus, 3, @"device encryption 0x3");
		CHECK(CKStringForQOS, -1, @"Default;quality of service 0");
		CHECK(CKStringForQOS, 9, @"Background");
		CHECK(CKStringForQOS, 17, @"Utility");
		CHECK(CKStringForQOS, 25, @"UserInitiated");
		CHECK(CKStringForQOS, 33, @"UserInteractive");
	}
	printf("%d failures\n", failures);
	return failures != 0;
}
