// CFLAGS: -framework Foundation -framework LocalAuthentication
//
// LAEnvironment (LocalAuthentication): what the user could authenticate with. Also passes on macOS 26.7.3.
// Prints PASS, or the failures with a non-zero exit status.
#import <Foundation/Foundation.h>
#import <LocalAuthentication/LocalAuthentication.h>
#include <stdio.h>

static int failures;

#define CHECK(...) do { if (!(__VA_ARGS__)) { printf("FAIL line %d: %s\n", __LINE__, #__VA_ARGS__); failures++; } } while (0)

@interface Observer : NSObject <LAEnvironmentObserver>
@end

@implementation Observer
@end

int main(void)
{
	@autoreleasepool {
		LAEnvironment *environment = LAEnvironment.currentUser;
		CHECK(environment != nil && environment == LAEnvironment.currentUser);

		LAEnvironmentState *state = environment.state;
		CHECK(state != nil && [state isEqual: environment.state]);
		CHECK([[[state copy] autorelease] isEqual: state]);

		LAEnvironmentMechanismUserPassword *password = state.userPassword;
		CHECK([password isKindOfClass: [LAEnvironmentMechanism class]]);
		CHECK([password.localizedName isEqual: @"User Password"]);
		CHECK([password.iconSystemName isEqual: @"lock.shield"]);
		CHECK(password.isSet || !password.isUsable);

		// Both ways to ask whether the user can be verified agree.
		LAContext *context = [[LAContext new] autorelease];
		CHECK(password.isUsable == [context canEvaluatePolicy: LAPolicyDeviceOwnerAuthentication error: NULL]);

		CHECK(state.companions != nil);
		CHECK([state.allMechanisms containsObject: password]);
		CHECK(state.allMechanisms.count == state.companions.count + (state.biometry != nil) + 1);

		Observer *observer = [[Observer new] autorelease];
		[environment removeObserver: observer]; // was never added
		[environment addObserver: observer];
		[environment removeObserver: observer];
	}
	if (failures == 0) {
		puts("PASS");
	}
	return failures != 0;
}
