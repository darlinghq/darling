/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Lubos Dolezel
 */
#import <Foundation/NSArray.h>
#import <Foundation/NSDate.h>
#import <Foundation/NSError.h>
#import <Foundation/NSException.h>
#import <Foundation/NSSet.h>
#import <Foundation/NSString.h>
#include <dispatch/dispatch.h>
#include <dlfcn.h>
#include <signal.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

@interface NSObject (RunningBoardProcessFixture)
+ (id)identifierWithPid:(pid_t)pid;
+ (id)handleForIdentifier:(id)identifier error:(NSError **)error;
+ (id)currentProcess;
+ (id)predicateMatchingHandle:(id)handle;
+ (id)descriptor;
+ (id)monitorWithConfiguration:(void (^)(id config))block;
- (pid_t)pid;
- (BOOL)isManaged;
- (id)currentState;
- (id)activeLimitations;
- (audit_token_t)auditToken;
- (unsigned char)taskState;
- (id)endowmentNamespaces;
- (id)process;
- (id)state;
- (void)setPredicates:(NSArray *)predicates;
- (void)setStateDescriptor:(id)descriptor;
- (void)setUpdateHandler:(void (^)(id, id, id))handler;
- (void)invalidate;
@end

enum { None = 1, RunningUnknown = 2, RunningSuspended = 3 };

#define CHECK(code, cond) do { if (!(cond)) { fprintf(stderr, "check %d failed: %s\n", code, #cond); return code; } } while (0)

int main(void)
{
	@autoreleasepool {
		if (!dlopen("/System/Library/PrivateFrameworks/RunningBoardServices.framework/Versions/A/RunningBoardServices", RTLD_NOW)) {
			fprintf(stderr, "%s\n", dlerror());
			return 2;
		}
		Class identifierClass = NSClassFromString(@"RBSProcessIdentifier");
		Class handleClass = NSClassFromString(@"RBSProcessHandle");
		Class predicateClass = NSClassFromString(@"RBSProcessPredicate");
		Class descriptorClass = NSClassFromString(@"RBSProcessStateDescriptor");
		Class monitorClass = NSClassFromString(@"RBSProcessMonitor");
		CHECK(3, identifierClass && handleClass && predicateClass && descriptorClass && monitorClass);

		id current = [handleClass currentProcess];
		id byId = [handleClass handleForIdentifier:[identifierClass identifierWithPid:getpid()] error:NULL];
		CHECK(4, current && [current pid] == getpid() && [current isEqual:byId] && [current hash] == [byId hash]);
		CHECK(5, [[current currentState] taskState] == RunningUnknown);
		CHECK(6, [[[current currentState] endowmentNamespaces] count] == 0);
		audit_token_t self_token = [current auditToken];
		CHECK(7, self_token.val[0] == (unsigned)-1 && self_token.val[6] == (unsigned)-1 && self_token.val[7] == (unsigned)-1 &&
		      self_token.val[5] == (unsigned)getpid() && self_token.val[1] == (unsigned)geteuid() &&
		      self_token.val[2] == (unsigned)getegid() && self_token.val[3] == (unsigned)getuid() &&
		      self_token.val[4] == (unsigned)getgid());
		CHECK(8, [current activeLimitations] != nil);

		BOOL raised = NO;
		@try {
			[predicateClass predicateMatchingHandle:nil];
		} @catch (NSException *e) {
			raised = [[e name] isEqual:NSInvalidArgumentException];
		}
		CHECK(19, raised);

		id descriptor = [descriptorClass descriptor];
		id copy = [descriptor copy];
		CHECK(9, copy != nil);

		pid_t child = fork();
		if (child == 0) {
			sleep(2);
			_exit(0);
		}
		NSError *error = nil;
		id childHandle = [handleClass handleForIdentifier:[identifierClass identifierWithPid:child] error:&error];
		CHECK(10, childHandle && [childHandle pid] == child);

		dispatch_semaphore_t exited = dispatch_semaphore_create(0);
		__block id seenProcess = nil;
		__block unsigned char seenState = 0;
		id monitor = [monitorClass monitorWithConfiguration:^(id config) {
			[config setPredicates:@[[predicateClass predicateMatchingHandle:childHandle]]];
			[config setStateDescriptor:descriptor];
			[config setUpdateHandler:^(id m, id process, id update) {
				seenProcess = process;
				seenState = [[update state] taskState];
				dispatch_semaphore_signal(exited);
			}];
		}];
		CHECK(11, monitor != nil);
		CHECK(12, dispatch_semaphore_wait(exited, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) == 0);
		CHECK(13, [seenProcess isEqual:childHandle] && seenState == None);
		[monitor invalidate];

		waitpid(child, NULL, 0);
		error = nil;
		CHECK(14, [handleClass handleForIdentifier:[identifierClass identifierWithPid:child] error:&error] == nil);
		CHECK(15, error != nil);
		CHECK(16, [[childHandle currentState] taskState] == None);
		audit_token_t dead = [childHandle auditToken];
		for (int i = 0; i < 8; i++)
			CHECK(17, dead.val[i] == (unsigned)-1);
		CHECK(18, ![childHandle isEqual:[handleClass currentProcess]]);
	}
	puts("ok");
	return 0;
}
