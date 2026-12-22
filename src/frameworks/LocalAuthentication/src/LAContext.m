/*
 This file is part of Darling.

 Copyright (C) 2025 Darling Developers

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

#import <LocalAuthentication/LAContext.h>

#import <Foundation/NSMethodSignature.h>
#import <Foundation/NSInvocation.h>
#import <darling-stub-forwarding.h>

struct la_context_state {
	NSString *localizedFallbackTitle;
	NSString *localizedCancelTitle;
	NSNumber *maxBiometryFailures;
	NSTimeInterval reuseDuration;
};

@implementation LAContext

- (instancetype)init
{
	self = [super init];
	if (self) {
		_private = calloc(1, sizeof(struct la_context_state));
		if (_private == NULL) {
			[self release];
			return nil;
		}
	}
	return self;
}

- (void)dealloc
{
	struct la_context_state *state = _private;

	if (state != NULL) {
		[state->localizedFallbackTitle release];
		[state->localizedCancelTitle release];
		[state->maxBiometryFailures release];
		free(state);
	}
	[super dealloc];
}

- (NSString *)localizedFallbackTitle
{
	return ((struct la_context_state *)_private)->localizedFallbackTitle;
}

- (void)setLocalizedFallbackTitle:(NSString *)title
{
	struct la_context_state *state = _private;
	NSString *copy = [title copy];

	[state->localizedFallbackTitle release];
	state->localizedFallbackTitle = copy;
}

- (NSString *)localizedCancelTitle
{
	return ((struct la_context_state *)_private)->localizedCancelTitle;
}

- (void)setLocalizedCancelTitle:(NSString *)title
{
	struct la_context_state *state = _private;
	NSString *copy = [title copy];

	[state->localizedCancelTitle release];
	state->localizedCancelTitle = copy;
}

- (NSNumber *)maxBiometryFailures
{
	return ((struct la_context_state *)_private)->maxBiometryFailures;
}

- (void)setMaxBiometryFailures:(NSNumber *)failures
{
	struct la_context_state *state = _private;

	[failures retain];
	[state->maxBiometryFailures release];
	state->maxBiometryFailures = failures;
}

- (NSTimeInterval)touchIDAuthenticationAllowableReuseDuration
{
	return ((struct la_context_state *)_private)->reuseDuration;
}

// GUESS: stored as given; the maximum is not known here.
- (void)setTouchIDAuthenticationAllowableReuseDuration:(NSTimeInterval)duration
{
	((struct la_context_state *)_private)->reuseDuration = duration;
}

// Nothing is ever verified, so there is no domain state.
- (NSData *)evaluatedPolicyDomainState
{
	return nil;
}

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

@end
