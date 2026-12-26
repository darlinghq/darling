/*
 This file is part of Darling.

 Copyright (C) 2022 Darling Team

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

#import <AuthenticationServices/ASAuthorizationError.h>
#import <dispatch/dispatch.h>
#import <AuthenticationServices/ASAuthorizationController.h>
#import <darling-stub-forwarding.h>

@implementation ASAuthorizationController

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

@synthesize authorizationRequests = _authorizationRequests;

// The documented delegate and presentation context provider references are weak. Weak references need the modern
// runtime, so the 32-bit slice only assigns them.
#if __LP64__
// Weak reference entry points of the runtime, which its public headers do not declare.
extern id objc_storeWeak(id *location, id object);
extern id objc_loadWeakRetained(id *location);
#define STORE_WEAK(ivar, value) objc_storeWeak((id *)&ivar, value)
#define LOAD_WEAK(ivar) [objc_loadWeakRetained((id *)&ivar) autorelease]
#else
#define STORE_WEAK(ivar, value) (ivar = value)
#define LOAD_WEAK(ivar) ivar
#endif

- (id<ASAuthorizationControllerDelegate>)delegate
{
    return LOAD_WEAK(_delegate);
}

- (void)setDelegate:(id<ASAuthorizationControllerDelegate>)delegate
{
    STORE_WEAK(_delegate, delegate);
}

- (id<ASAuthorizationControllerPresentationContextProviding>)presentationContextProvider
{
    return LOAD_WEAK(_presentationContextProvider);
}

- (void)setPresentationContextProvider:(id<ASAuthorizationControllerPresentationContextProviding>)provider
{
    STORE_WEAK(_presentationContextProvider, provider);
}

- (instancetype)initWithAuthorizationRequests:(NSArray<ASAuthorizationRequest *> *)authorizationRequests
{
    self = [super init];
    if (self) {
        _authorizationRequests = [authorizationRequests copy];
    }
    return self;
}

- (void)dealloc
{
    STORE_WEAK(_delegate, nil);
    STORE_WEAK(_presentationContextProvider, nil);
    [_authorizationRequests release];
    [super dealloc];
}

// Darling has no authenticator, password manager or account service, so no request can be handled: the delegate
// gets ASAuthorizationErrorNotHandled, on the main queue, after this method has returned.
- (void)performRequests
{
    _pending = YES;
    dispatch_async(dispatch_get_main_queue(), ^{
        [self finishWithCode:ASAuthorizationErrorNotHandled];
    });
}

- (void)cancel
{
    if (_pending) {
        _pending = NO;
        dispatch_async(dispatch_get_main_queue(), ^{
            _pending = YES;
            [self finishWithCode:ASAuthorizationErrorCanceled];
        });
    }
}

- (void)finishWithCode:(ASAuthorizationError)code
{
    if (!_pending) {
        return;
    }
    _pending = NO;
    id<ASAuthorizationControllerDelegate> delegate = self.delegate;
    if ([delegate respondsToSelector:@selector(authorizationController:didCompleteWithError:)]) {
        [delegate authorizationController:self didCompleteWithError:[NSError errorWithDomain:ASAuthorizationErrorDomain code:code userInfo:nil]];
    }
}

@end
