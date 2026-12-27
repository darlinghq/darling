// CFLAGS: -framework Foundation -framework AuthenticationServices
// Copyright (C) 2026 Darling developers
//
// Verify the six passkey extension and browser credential manager classes
// link and behave cleanly on Darling.
#import <Foundation/Foundation.h>
#import <AuthenticationServices/AuthenticationServices.h>
#include <dispatch/dispatch.h>
#include <stdio.h>

#pragma clang diagnostic ignored "-Wunguarded-availability-new"

static int failures = 0;
#define CHECK(cond) do { int ok_ = (cond) ? 1 : 0; printf("%s: %s\n", ok_ ? "PASS" : "FAIL", #cond); if (!ok_) failures++; } while (0)

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];

	// LargeBlobRegistrationInput
	ASAuthorizationPublicKeyCredentialLargeBlobRegistrationInput *lbRegReq =
		[[[ASAuthorizationPublicKeyCredentialLargeBlobRegistrationInput alloc]
			initWithSupportRequirement:ASAuthorizationPublicKeyCredentialLargeBlobSupportRequirementRequired] autorelease];
	CHECK(ASAuthorizationPublicKeyCredentialLargeBlobSupportRequirementRequired == 0);
	CHECK(ASAuthorizationPublicKeyCredentialLargeBlobSupportRequirementPreferred == 1);
	CHECK(lbRegReq != nil);
	CHECK(lbRegReq.supportRequirement == ASAuthorizationPublicKeyCredentialLargeBlobSupportRequirementRequired);
	lbRegReq.supportRequirement = ASAuthorizationPublicKeyCredentialLargeBlobSupportRequirementPreferred;
	CHECK(lbRegReq.supportRequirement == ASAuthorizationPublicKeyCredentialLargeBlobSupportRequirementPreferred);

	// LargeBlobAssertionInput
	ASAuthorizationPublicKeyCredentialLargeBlobAssertionInput *lbRead =
		[[[ASAuthorizationPublicKeyCredentialLargeBlobAssertionInput alloc]
			initWithOperation:ASAuthorizationPublicKeyCredentialLargeBlobAssertionOperationRead] autorelease];
	ASAuthorizationPublicKeyCredentialLargeBlobAssertionInput *lbWrite =
		[[[ASAuthorizationPublicKeyCredentialLargeBlobAssertionInput alloc]
			initWithOperation:ASAuthorizationPublicKeyCredentialLargeBlobAssertionOperationWrite] autorelease];
	CHECK(ASAuthorizationPublicKeyCredentialLargeBlobAssertionOperationRead == 0);
	CHECK(ASAuthorizationPublicKeyCredentialLargeBlobAssertionOperationWrite == 1);
	CHECK(lbRead.operation == ASAuthorizationPublicKeyCredentialLargeBlobAssertionOperationRead);
	CHECK(lbRead.dataToWrite == nil);
	NSMutableData *mutablePayload = [NSMutableData dataWithBytes:"abc" length:3];
	lbWrite.dataToWrite = mutablePayload;
	[mutablePayload replaceBytesInRange:NSMakeRange(0, 1) withBytes:"z"];
	CHECK(lbWrite.operation == ASAuthorizationPublicKeyCredentialLargeBlobAssertionOperationWrite);
	CHECK([lbWrite.dataToWrite isEqualToData:[NSData dataWithBytes:"abc" length:3]]);
	lbWrite.dataToWrite = lbWrite.dataToWrite;
	CHECK([lbWrite.dataToWrite isEqualToData:[NSData dataWithBytes:"abc" length:3]]);
	lbWrite.dataToWrite = nil;
	CHECK(lbWrite.dataToWrite == nil);

	// PRFAssertionInputValues
	NSMutableData *salt1 = [NSMutableData dataWithBytes:"1111" length:4];
	NSMutableData *salt2 = [NSMutableData dataWithBytes:"2222" length:4];
	ASAuthorizationPublicKeyCredentialPRFAssertionInputValues *prfValues =
		[[[ASAuthorizationPublicKeyCredentialPRFAssertionInputValues alloc]
			initWithSaltInput1:salt1 saltInput2:salt2] autorelease];
	[salt1 replaceBytesInRange:NSMakeRange(0, 1) withBytes:"x"];
	[salt2 replaceBytesInRange:NSMakeRange(0, 1) withBytes:"y"];
	CHECK([prfValues.saltInput1 isEqualToData:[NSData dataWithBytes:"1111" length:4]]);
	CHECK([prfValues.saltInput2 isEqualToData:[NSData dataWithBytes:"2222" length:4]]);
	ASAuthorizationPublicKeyCredentialPRFAssertionInputValues *prfValuesOne =
		[[[ASAuthorizationPublicKeyCredentialPRFAssertionInputValues alloc]
			initWithSaltInput1:[NSData dataWithBytes:"a" length:1] saltInput2:nil] autorelease];
	CHECK(prfValuesOne.saltInput2 == nil);

	// PRFRegistrationInput
	ASAuthorizationPublicKeyCredentialPRFRegistrationInput *prfCheck =
		[ASAuthorizationPublicKeyCredentialPRFRegistrationInput checkForSupport];
	CHECK(prfCheck != nil);
	CHECK(prfCheck.shouldCheckForSupport == YES);
	CHECK(prfCheck.inputValues == nil);
	ASAuthorizationPublicKeyCredentialPRFRegistrationInput *prfWithVals =
		[[[ASAuthorizationPublicKeyCredentialPRFRegistrationInput alloc] initWithInputValues:prfValues] autorelease];
	CHECK(prfWithVals.shouldCheckForSupport == YES);
	CHECK(prfWithVals.inputValues == prfValues);
	ASAuthorizationPublicKeyCredentialPRFRegistrationInput *prfNil =
		[[[ASAuthorizationPublicKeyCredentialPRFRegistrationInput alloc] initWithInputValues:nil] autorelease];
	CHECK(prfNil.shouldCheckForSupport == NO);
	CHECK(prfNil.inputValues == nil);

	// PRFAssertionInput
	NSData *credID = [NSData dataWithBytes:"cred" length:4];
	NSMutableDictionary *perCred = [NSMutableDictionary dictionaryWithObject:prfValuesOne forKey:credID];
	ASAuthorizationPublicKeyCredentialPRFAssertionInput *prfAssert =
		[[[ASAuthorizationPublicKeyCredentialPRFAssertionInput alloc]
			initWithInputValues:prfValues perCredentialInputValues:perCred] autorelease];
	[perCred removeAllObjects];
	CHECK(prfAssert.inputValues == prfValues);
	CHECK([prfAssert.perCredentialInputValues count] == 1);
	CHECK([prfAssert.perCredentialInputValues objectForKey:credID] == prfValuesOne);
	ASAuthorizationPublicKeyCredentialPRFAssertionInput *prfAssertNil =
		[[[ASAuthorizationPublicKeyCredentialPRFAssertionInput alloc]
			initWithInputValues:nil perCredentialInputValues:nil] autorelease];
	CHECK(prfAssertNil.inputValues == nil);
	CHECK(prfAssertNil.perCredentialInputValues == nil);

	// WebBrowserPublicKeyCredentialManager
	CHECK(ASAuthorizationWebBrowserPublicKeyCredentialManagerAuthorizationStateAuthorized == 0);
	CHECK(ASAuthorizationWebBrowserPublicKeyCredentialManagerAuthorizationStateDenied == 1);
	CHECK(ASAuthorizationWebBrowserPublicKeyCredentialManagerAuthorizationStateNotDetermined == 2);
	CHECK(ASAuthorizationWebBrowserPublicKeyCredentialManager.isDeviceConfiguredForPasskeys == NO);
	ASAuthorizationWebBrowserPublicKeyCredentialManager *manager =
		[[[ASAuthorizationWebBrowserPublicKeyCredentialManager alloc] init] autorelease];
	CHECK(manager.authorizationStateForPlatformCredentials ==
		ASAuthorizationWebBrowserPublicKeyCredentialManagerAuthorizationStateDenied);

	dispatch_semaphore_t sem1 = dispatch_semaphore_create(0);
	__block ASAuthorizationWebBrowserPublicKeyCredentialManagerAuthorizationState gotState =
		ASAuthorizationWebBrowserPublicKeyCredentialManagerAuthorizationStateNotDetermined;
	__block BOOL offMain1 = NO;
	dispatch_retain(sem1);
	[manager requestAuthorizationForPublicKeyCredentials:^(ASAuthorizationWebBrowserPublicKeyCredentialManagerAuthorizationState state) {
		gotState = state;
		offMain1 = ![NSThread isMainThread];
		dispatch_semaphore_signal(sem1);
		dispatch_release(sem1);
	}];
	long wait1 = dispatch_semaphore_wait(sem1, dispatch_time(DISPATCH_TIME_NOW, 5LL * NSEC_PER_SEC));
	dispatch_release(sem1);
	CHECK(wait1 == 0);
	if (wait1 == 0) {
		CHECK(gotState == ASAuthorizationWebBrowserPublicKeyCredentialManagerAuthorizationStateDenied);
		CHECK(offMain1);
	}

	dispatch_semaphore_t sem2 = dispatch_semaphore_create(0);
	__block BOOL gotEmpty = NO;
	__block BOOL offMain2 = NO;
	dispatch_retain(sem2);
	[manager platformCredentialsForRelyingParty:@"example.com" completionHandler:^(NSArray *credentials) {
		gotEmpty = (credentials != nil && [credentials count] == 0);
		offMain2 = ![NSThread isMainThread];
		dispatch_semaphore_signal(sem2);
		dispatch_release(sem2);
	}];
	long wait2 = dispatch_semaphore_wait(sem2, dispatch_time(DISPATCH_TIME_NOW, 5LL * NSEC_PER_SEC));
	dispatch_release(sem2);
	CHECK(wait2 == 0);
	if (wait2 == 0) {
		CHECK(gotEmpty);
		CHECK(offMain2);
	}

	id nilHandler = nil;
	[manager requestAuthorizationForPublicKeyCredentials:nilHandler];
	[manager platformCredentialsForRelyingParty:@"example.com" completionHandler:nilHandler];

	[pool drain];
	printf(failures ? "FAILED\n" : "OK\n");
	return failures ? 1 : 0;
}
