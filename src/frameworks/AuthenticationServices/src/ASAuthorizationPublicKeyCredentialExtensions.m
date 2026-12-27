/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Team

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

#import <AuthenticationServices/ASAuthorizationPublicKeyCredentialLargeBlobRegistrationInput.h>
#import <AuthenticationServices/ASAuthorizationPublicKeyCredentialLargeBlobAssertionInput.h>
#import <AuthenticationServices/ASAuthorizationPublicKeyCredentialPRFAssertionInputValues.h>
#import <AuthenticationServices/ASAuthorizationPublicKeyCredentialPRFRegistrationInput.h>
#import <AuthenticationServices/ASAuthorizationPublicKeyCredentialPRFAssertionInput.h>
#import <AuthenticationServices/ASAuthorizationWebBrowserPublicKeyCredentialManager.h>
#include <dispatch/dispatch.h>

@implementation ASAuthorizationPublicKeyCredentialLargeBlobRegistrationInput

- (instancetype)initWithSupportRequirement:(ASAuthorizationPublicKeyCredentialLargeBlobSupportRequirement)requirement
{
	if ((self = [super init]) != nil) {
		_supportRequirement = requirement;
	}
	return self;
}

- (ASAuthorizationPublicKeyCredentialLargeBlobSupportRequirement)supportRequirement
{
	return _supportRequirement;
}

- (void)setSupportRequirement:(ASAuthorizationPublicKeyCredentialLargeBlobSupportRequirement)supportRequirement
{
	_supportRequirement = supportRequirement;
}

@end

@implementation ASAuthorizationPublicKeyCredentialLargeBlobAssertionInput

- (instancetype)initWithOperation:(ASAuthorizationPublicKeyCredentialLargeBlobAssertionOperation)operation
{
	if ((self = [super init]) != nil) {
		_operation = operation;
	}
	return self;
}

- (ASAuthorizationPublicKeyCredentialLargeBlobAssertionOperation)operation
{
	return _operation;
}

- (NSData *)dataToWrite
{
	return _dataToWrite;
}

- (void)setDataToWrite:(NSData *)dataToWrite
{
	if (_dataToWrite != dataToWrite) {
		[_dataToWrite release];
		_dataToWrite = [dataToWrite copy];
	}
}

- (void)dealloc
{
	[_dataToWrite release];
	[super dealloc];
}

@end

@implementation ASAuthorizationPublicKeyCredentialPRFAssertionInputValues

- (instancetype)initWithSaltInput1:(NSData *)saltInput1 saltInput2:(NSData *)saltInput2
{
	if ((self = [super init]) != nil) {
		_saltInput1 = [saltInput1 copy];
		_saltInput2 = [saltInput2 copy];
	}
	return self;
}

- (NSData *)saltInput1
{
	return _saltInput1;
}

- (NSData *)saltInput2
{
	return _saltInput2;
}

- (void)dealloc
{
	[_saltInput1 release];
	[_saltInput2 release];
	[super dealloc];
}

@end

@implementation ASAuthorizationPublicKeyCredentialPRFRegistrationInput

+ (ASAuthorizationPublicKeyCredentialPRFRegistrationInput *)checkForSupport
{
	ASAuthorizationPublicKeyCredentialPRFRegistrationInput *input = [[self alloc] initWithInputValues:nil];
	if (input != nil) {
		input->_shouldCheckForSupport = YES;
	}
	return [input autorelease];
}

- (instancetype)initWithInputValues:(ASAuthorizationPublicKeyCredentialPRFAssertionInputValues *)inputValues
{
	if ((self = [super init]) != nil) {
		_inputValues = [inputValues retain];
		_shouldCheckForSupport = (inputValues != nil);
	}
	return self;
}

- (BOOL)shouldCheckForSupport
{
	return _shouldCheckForSupport;
}

- (ASAuthorizationPublicKeyCredentialPRFAssertionInputValues *)inputValues
{
	return _inputValues;
}

- (void)dealloc
{
	[_inputValues release];
	[super dealloc];
}

@end

@implementation ASAuthorizationPublicKeyCredentialPRFAssertionInput

- (instancetype)initWithInputValues:(ASAuthorizationPublicKeyCredentialPRFAssertionInputValues *)inputValues
           perCredentialInputValues:(NSDictionary<NSData *, ASAuthorizationPublicKeyCredentialPRFAssertionInputValues *> *)perCredentialInputValues
{
	if ((self = [super init]) != nil) {
		_inputValues = [inputValues retain];
		_perCredentialInputValues = [perCredentialInputValues copy];
	}
	return self;
}

- (ASAuthorizationPublicKeyCredentialPRFAssertionInputValues *)inputValues
{
	return _inputValues;
}

- (NSDictionary<NSData *, ASAuthorizationPublicKeyCredentialPRFAssertionInputValues *> *)perCredentialInputValues
{
	return _perCredentialInputValues;
}

- (void)dealloc
{
	[_inputValues release];
	[_perCredentialInputValues release];
	[super dealloc];
}

@end

@implementation ASAuthorizationWebBrowserPublicKeyCredentialManager

+ (BOOL)isDeviceConfiguredForPasskeys
{
	// There is no passkey provider.
	return NO;
}

- (ASAuthorizationWebBrowserPublicKeyCredentialManagerAuthorizationState)authorizationStateForPlatformCredentials
{
	return ASAuthorizationWebBrowserPublicKeyCredentialManagerAuthorizationStateDenied;
}

- (void)requestAuthorizationForPublicKeyCredentials:(void (^)(ASAuthorizationWebBrowserPublicKeyCredentialManagerAuthorizationState authorizationState))completionHandler
{
	if (completionHandler == nil)
		return;
	completionHandler = [completionHandler copy];
	dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
		NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
		@try {
			completionHandler(ASAuthorizationWebBrowserPublicKeyCredentialManagerAuthorizationStateDenied);
		} @finally {
			[pool drain];
		}
	});
	[completionHandler release];
}

- (void)platformCredentialsForRelyingParty:(NSString *)relyingParty
                         completionHandler:(void (^)(NSArray *credentials))completionHandler
{
	if (completionHandler == nil)
		return;
	completionHandler = [completionHandler copy];
	dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
		NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
		@try {
			completionHandler(@[]);
		} @finally {
			[pool drain];
		}
	});
	[completionHandler release];
}

@end
