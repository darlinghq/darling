/*
This file is part of Darling.

Copyright (C) 2027 Lubos Dolezel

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

// CFLAGS: -framework Foundation -framework LocalAuthentication
#import <Foundation/Foundation.h>
#import <LocalAuthentication/LocalAuthentication.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static int callbacks;
static int problems;

static void start(LAContext *context, LAPolicy policy, dispatch_semaphore_t done)
{
	pthread_t caller = pthread_self();
	[context evaluatePolicy:policy localizedReason:@"Confirm the local authentication test."
		reply:^(BOOL ok, NSError *error) {
		if (pthread_equal(pthread_self(), caller) || (ok && error) ||
		    (!ok && ![error.domain isEqualToString:LAErrorDomain]))
			__atomic_add_fetch(&problems, 1, __ATOMIC_RELAXED);
		printf("REPLY %ld\n", ok ? 0L : (long)[error code]);
		__atomic_add_fetch(&callbacks, 1, __ATOMIC_RELAXED);
		dispatch_semaphore_signal(done);
	}];
}

static double milliseconds(void)
{
	struct timespec time;
	clock_gettime(CLOCK_MONOTONIC, &time);
	return time.tv_sec * 1000.0 + time.tv_nsec / 1e6;
}

static void probe(LAContext *context, LAPolicy policy)
{
	NSError *stale = [NSError errorWithDomain:@"stale" code:1 userInfo:nil];
	NSError *error = stale;
	double start = milliseconds();
	BOOL available = [context canEvaluatePolicy:policy error:&error];
	double end = milliseconds();
	if (available ? error != nil : error == stale) {
		puts("FAIL: the error does not fit the answer");
		exit(1);
	}
	NSData *domain = [context evaluatedPolicyDomainState];
	printf("PROBE %ld %ld %.0f ", available ? 0L : (long)[error code], (long)context.biometryType, end - start);
	const unsigned char *bytes = [domain bytes];
	for (NSUInteger i = 0; i < [domain length]; i++)
		printf("%02x", bytes[i]);
	puts(domain ? "" : "-");
}

int main(int argc, char **argv)
{
	if (argc < 3)
		return 2;
	setvbuf(stdout, NULL, _IOLBF, 0);
	@autoreleasepool {
		const char *mode = argv[1];
		LAPolicy policy = (LAPolicy)atoi(argv[2]);
		LAContext *context = [[LAContext alloc] init];
		printf("PID %d\n", getpid());
		if (!strcmp(mode, "probe")) {
			probe(context, policy);
			// A second call, and one of a program that holds the context's own lock.
			@synchronized (context) {
				probe(context, policy);
			}
			[context release];
			return 0;
		}

		context.localizedReason = @"Context reason";
		if (![context.localizedReason isEqualToString:@"Context reason"] ||
		    context.interactionNotAllowed || context.touchIDAuthenticationAllowableReuseDuration != 0 ||
		    context.evaluatedPolicyDomainState || context.biometryType != LABiometryTypeNone)
			return 1;
		if (!strcmp(mode, "noninteractive"))
			context.interactionNotAllowed = YES;
		if (!strcmp(mode, "invalid"))
			[context invalidate];
		if (!strcmp(mode, "hidden"))
			context.localizedFallbackTitle = @"";
		if (!strcmp(mode, "titled")) {
			context.localizedFallbackTitle = @"Test fallback";
			context.localizedCancelTitle = @"Test cancel";
		}
		if (!strcmp(mode, "reuse"))
			context.touchIDAuthenticationAllowableReuseDuration = 30;

		dispatch_semaphore_t done = dispatch_semaphore_create(0);
		uint64_t deadline = dispatch_time(DISPATCH_TIME_NOW, 80 * NSEC_PER_SEC);
		int count = 1;
		start(context, policy, done);
		if (!strcmp(mode, "concurrent")) {
			start(context, policy, done);
			count++;
		}
		if (!strcmp(mode, "release")) {
			[context release];
			context = nil;
		}
		if (!strcmp(mode, "invalidate")) {
			usleep(750000);
			[context invalidate];
		}
		for (int i = 0; i < count; i++) {
			if (dispatch_semaphore_wait(done, deadline))
				return 1;
		}
		if (!strcmp(mode, "repeat") || !strcmp(mode, "reuse")) {
			start(context, policy, done);
			if (dispatch_semaphore_wait(done, deadline))
				return 1;
			count++;
		}
		usleep(150000);
		BOOL ok = __atomic_load_n(&callbacks, __ATOMIC_RELAXED) == count &&
		          __atomic_load_n(&problems, __ATOMIC_RELAXED) == 0;
		[context release];
		dispatch_release(done);
		return ok ? 0 : 1;
	}
}
