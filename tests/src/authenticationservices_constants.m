// CFLAGS: -framework Foundation -framework AuthenticationServices
//
// ASAuthorizationErrorDomain and the public key credential attestation kind and user verification
// preference strings. Values from a black-box probe on macOS 26.1 (public symbols, dlsym/NSLog).
// Prints OK, or the failures with a non-zero exit status.
#import <AuthenticationServices/AuthenticationServices.h>
#import <Foundation/Foundation.h>
#include <stdio.h>

static int failures;

#define CHECK(name, expected) do { \
	if (![name isEqualToString:expected]) { \
		printf("FAIL: " #name " is %s, expected %s\n", [name UTF8String], [expected UTF8String]); \
		failures++; \
	} \
} while (0)

int main(void)
{
	@autoreleasepool {
		CHECK(ASAuthorizationErrorDomain, @"com.apple.AuthenticationServices.AuthorizationError");
		CHECK(ASAuthorizationPublicKeyCredentialAttestationKindNone, @"none");
		CHECK(ASAuthorizationPublicKeyCredentialAttestationKindDirect, @"direct");
		CHECK(ASAuthorizationPublicKeyCredentialAttestationKindIndirect, @"indirect");
		CHECK(ASAuthorizationPublicKeyCredentialAttestationKindEnterprise, @"enterprise");
		CHECK(ASAuthorizationPublicKeyCredentialUserVerificationPreferenceDiscouraged, @"discouraged");
		CHECK(ASAuthorizationPublicKeyCredentialUserVerificationPreferencePreferred, @"preferred");
		CHECK(ASAuthorizationPublicKeyCredentialUserVerificationPreferenceRequired, @"required");
	}
	printf(failures ? "FAILED\n" : "OK\n");
	return failures ? 1 : 0;
}
