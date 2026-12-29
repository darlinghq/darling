// Copyright (C) 2026 Lubos Dolezel
//
// The part of the public Objective-C headers that the Swift API of AuthenticationServices refers to.
#import <AppKit/AppKit.h>
#import <AuthenticationServices/ASAuthorizationCredential.h>
#import <AuthenticationServices/ASAuthorizationError.h>
#import <AuthenticationServices/ASAuthorizationPlatformPublicKeyCredentialAssertion.h>
#import <AuthenticationServices/ASAuthorizationPlatformPublicKeyCredentialAssertionRequest.h>
#import <AuthenticationServices/ASAuthorizationPlatformPublicKeyCredentialRegistration.h>
#import <AuthenticationServices/ASAuthorizationPlatformPublicKeyCredentialRegistrationRequest.h>
#import <AuthenticationServices/ASAuthorizationProvider.h>
#import <AuthenticationServices/ASAuthorizationRequest.h>
#import <AuthenticationServices/ASPasswordCredential.h>

// The presentation anchor of the iOSSupport (Mac Catalyst) variant. One binary serves both variants.
@interface UIWindow : NSObject
@end
