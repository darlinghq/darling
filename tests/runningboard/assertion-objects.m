/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Lubos Dolezel
 */
#import <Foundation/NSArray.h>
#import <Foundation/NSDate.h>
#import <Foundation/NSError.h>
#import <Foundation/NSException.h>
#import <Foundation/NSRunLoop.h>
#import <Foundation/NSString.h>
#include <dispatch/dispatch.h>
#include <dlfcn.h>
#include <stdio.h>
#include <unistd.h>

@interface NSObject (RunningBoardFixture)
+ (id)targetWithPid:(pid_t)pid;
+ (id)currentProcess;
+ (id)attributeWithDomain:(NSString *)domain name:(NSString *)name;
- (id)initWithExplanation:(NSString *)explanation target:(id)target attributes:(NSArray *)attributes;
- (BOOL)acquireWithError:(NSError **)error;
- (void)acquireWithInvalidationHandler:(void (^)(id, NSError *))handler;
- (BOOL)isValid;
- (void)invalidate;
@end

int main(void)
{
	@autoreleasepool {
		if (!dlopen("/System/Library/PrivateFrameworks/RunningBoardServices.framework/Versions/A/RunningBoardServices", RTLD_NOW)) {
			fprintf(stderr, "%s\n", dlerror());
			return 2;
		}

		Class targetClass = NSClassFromString(@"RBSTarget");
		Class attributeClass = NSClassFromString(@"RBSDomainAttribute");
		Class assertionClass = NSClassFromString(@"RBSAssertion");
		id target = [targetClass targetWithPid:getpid()];
		id current = [targetClass currentProcess];
		if (!target || ![target isEqual:current] || [target hash] != [current hash])
			return 3;

		BOOL rejectedPID = NO;
		@try {
			[targetClass targetWithPid:-1];
		} @catch (NSException *exception) {
			rejectedPID = [exception.name isEqualToString:NSInternalInconsistencyException];
		}
		if (!rejectedPID)
			return 4;

		id attribute = [attributeClass attributeWithDomain:@"org.darling.fixture" name:@"Unknown"];
		id equivalent = [attributeClass attributeWithDomain:@"org.darling.fixture" name:@"Unknown"];
		if (!attribute || ![attribute isEqual:equivalent] || [attribute hash] != [equivalent hash])
			return 5;

		id assertion = [[assertionClass alloc] initWithExplanation:@"Fixture" target:target attributes:@[attribute]];
		NSError *error = nil;
		if (!assertion || [assertion isValid] || [assertion acquireWithError:&error] ||
		    [assertion isValid] || ![error.domain isEqualToString:@"RBSAssertionErrorDomain"] || error.code != 2)
			return 6;

		dispatch_semaphore_t done = dispatch_semaphore_create(0);
		__block NSInteger failureCode = 0;
		id asyncAssertion = [[assertionClass alloc] initWithExplanation:@"Async fixture" target:target attributes:@[attribute]];
		[asyncAssertion acquireWithInvalidationHandler:^(id failed, NSError *failure) {
			if (asyncAssertion == failed && [failure.domain isEqualToString:@"RBSAssertionErrorDomain"])
				failureCode = failure.code;
			dispatch_semaphore_signal(done);
		}];
		NSDate *deadline = [NSDate dateWithTimeIntervalSinceNow:5];
		long waitResult;
		while ((waitResult = dispatch_semaphore_wait(done, DISPATCH_TIME_NOW)) != 0 &&
		       [deadline timeIntervalSinceNow] > 0) {
			[[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.01]];
		}
		[asyncAssertion invalidate];
		[asyncAssertion release];
		if (waitResult != 0)
			return 7;
		dispatch_release(done);
		if (failureCode != 2)
			return 7;

		[assertion invalidate];
		error = nil;
		if ([assertion acquireWithError:&error] || [assertion isValid] ||
		    ![error.domain isEqualToString:@"RBSAssertionErrorDomain"] || error.code != 1)
			return 8;
		[assertion release];

		puts("PASS RunningBoard targets and rejected assertions");
	}
	return 0;
}
