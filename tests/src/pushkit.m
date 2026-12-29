/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* Verifies the PushKit.framework follow-up (MRC):
   - Rung 4 exact string constants (all 6, linked and dlsym)
   - Rung 4 ObjC classes + Darling forwarding-stub contract for the 3 new
     classes (PKPublicChannel, PKUserNotificationsRemoteNotificationServiceConnection,
     PKVoIPPushMetadata) -- validates Darling stub contract only, NOT macOS
     runtime semantics
   - Regression checks for existing PKPushCredentials, PKPushPayload, PKPushRegistry */

#import <PushKit/PushKit.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int capture_stderr_begin(int *saved_fd, int pfd[2])
{
	if (fflush(stderr) != 0) {
		return -1;
	}
	*saved_fd = dup(STDERR_FILENO);
	if (*saved_fd < 0 || pipe(pfd) != 0) {
		if (*saved_fd >= 0) {
			close(*saved_fd);
			*saved_fd = -1;
		}
		return -1;
	}
	if (dup2(pfd[1], STDERR_FILENO) < 0) {
		close(pfd[0]);
		close(pfd[1]);
		close(*saved_fd);
		*saved_fd = -1;
		return -1;
	}
	return 0;
}

static void capture_stderr_end(int saved_fd, int pfd[2], char *buf, size_t buf_sz)
{
	size_t used = 0;
	fflush(stderr);
	dup2(saved_fd, STDERR_FILENO);
	close(saved_fd);
	close(pfd[1]);
	while (used + 1 < buf_sz) {
		ssize_t n = read(pfd[0], buf + used, buf_sz - 1 - used);
		if (n <= 0) {
			break;
		}
		used += (size_t)n;
	}
	buf[used] = '\0';
	close(pfd[0]);
}

static int check_const(void *h, const char *name, NSString *linked_val, NSString *expected)
{
	int failures = 0;
	if (linked_val == nil || ![linked_val isEqualToString:expected] ||
	    strcmp([linked_val UTF8String], [expected UTF8String]) != 0) {
		printf("FAIL linked %s mismatch\n", name);
		++failures;
	}
	(void)dlerror();
	NSString *const *sym = (NSString *const *)dlsym(h, name);
	if (sym == NULL || *sym == nil || ![*sym isEqualToString:expected]) {
		printf("FAIL dlsym %s mismatch\n", name);
		++failures;
	}
	return failures;
}

static int check_stub_class(Class linked_cls, NSString *name)
{
	int failures = 0;
	Class cls_ns = NSClassFromString(name);
	Class cls_rt = objc_getClass([name UTF8String]);
	if (linked_cls == Nil || cls_ns != linked_cls || cls_rt != linked_cls) {
		printf("FAIL %s class lookup mismatch\n", [name UTF8String]);
		return 1;
	}
	if (!class_isMetaClass(object_getClass(linked_cls))) {
		printf("FAIL %s metaclass check\n", [name UTF8String]);
		++failures;
	}
	if (class_getSuperclass(linked_cls) != [NSObject class]) {
		printf("FAIL %s superclass is %s, expected NSObject\n",
			[name UTF8String], class_getName(class_getSuperclass(linked_cls)));
		++failures;
	}
	unsigned int ivar_count = 0;
	Ivar *ivars = class_copyIvarList(linked_cls, &ivar_count);
	if (ivars != NULL) {
		free(ivars);
	}
	if (ivar_count != 0) {
		printf("FAIL %s has %u fabricated ivars (expected 0)\n", [name UTF8String], ivar_count);
		++failures;
	}
	id inst = [[linked_cls alloc] init];
	if (inst == nil || ![inst isKindOfClass:linked_cls]) {
		printf("FAIL [[%s alloc] init] failed\n", [name UTF8String]);
		[inst release];
		return failures + 1;
	}

	SEL cls_sel = NSSelectorFromString(@"pushkitProbeUnknownClass");
	SEL inst_sel = NSSelectorFromString(@"pushkitProbeUnknownInstance");
	int saved_fd = -1;
	int pfd[2] = { -1, -1 };
	char buf[1024];
	id c_ret = nil;
	id i_ret = nil;
	if (capture_stderr_begin(&saved_fd, pfd) != 0) {
		printf("FAIL %s stderr capture setup\n", [name UTF8String]);
		[inst release];
		return failures + 1;
	}
	@try {
		c_ret = [linked_cls performSelector:cls_sel];
		i_ret = [inst performSelector:inst_sel];
	} @catch (NSException *exc) {
		capture_stderr_end(saved_fd, pfd, buf, sizeof(buf));
		printf("FAIL %s forwarding threw exception: %s\n", [name UTF8String], [[exc name] UTF8String]);
		[inst release];
		return failures + 1;
	}
	capture_stderr_end(saved_fd, pfd, buf, sizeof(buf));
	if (c_ret != nil || i_ret != nil) {
		printf("FAIL %s forwarding returned non-nil\n", [name UTF8String]);
		++failures;
	}
	if (strstr(buf, "Stub called:") == NULL ||
	    strstr(buf, "pushkitProbeUnknownClass") == NULL ||
	    strstr(buf, "pushkitProbeUnknownInstance") == NULL) {
		printf("FAIL %s forwarding missing stderr log (got: %s)\n", [name UTF8String], buf);
		++failures;
	}
	[inst release];
	return failures;
}

int main(void)
{
	@autoreleasepool {
		int failures = 0;
		void *h = dlopen("/System/Library/Frameworks/PushKit.framework/Versions/A/PushKit", RTLD_NOW);
		if (h == NULL) {
			const char *err = dlerror();
			printf("FAIL dlopen PushKit: %s\n", err ? err : "(unknown)");
			return 1;
		}

		failures += check_const(h, "PKPushTypeVoIP", PKPushTypeVoIP, @"PKPushTypeVoIP");
		failures += check_const(h, "PKPushTypeComplication", PKPushTypeComplication, @"PKPushTypeComplication");
		failures += check_const(h, "PKPushTypeFileProvider", PKPushTypeFileProvider, @"PKPushTypeFileProvider");
		failures += check_const(h, "PKNonMacTokenName", PKNonMacTokenName, @"TokenName");
		failures += check_const(h, "PKPushIncomingCallReportedNotification", PKPushIncomingCallReportedNotification, @"PKPushIncomingCallReportedNotification");
		failures += check_const(h, "PKPushTypeUserNotifications", PKPushTypeUserNotifications, @"PKPushTypeUserNotifications");

		failures += check_stub_class([PKPublicChannel class], @"PKPublicChannel");
		failures += check_stub_class([PKUserNotificationsRemoteNotificationServiceConnection class], @"PKUserNotificationsRemoteNotificationServiceConnection");
		failures += check_stub_class([PKVoIPPushMetadata class], @"PKVoIPPushMetadata");

		/* Regression checks for existing 3 classes */
		if (class_getSuperclass(NSClassFromString(@"PKPushCredentials")) != [NSObject class] ||
		    class_getSuperclass(NSClassFromString(@"PKPushPayload")) != [NSObject class] ||
		    class_getSuperclass(NSClassFromString(@"PKPushRegistry")) != [NSObject class]) {
			printf("FAIL existing PushKit class superclass check\n");
			++failures;
		}
		dispatch_queue_t q = dispatch_queue_create("org.darlinghq.pushkit-test", DISPATCH_QUEUE_SERIAL);
		if (q == NULL) {
			printf("FAIL dispatch_queue_create returned NULL\n");
			++failures;
		} else {
			PKPushRegistry *reg = [[PKPushRegistry alloc] initWithQueue:q];
			if (reg == nil ||
			    [reg pushTokenForType:PKPushTypeVoIP] != nil ||
			    [reg pushTokenForType:PKPushTypeUserNotifications] != nil) {
				printf("FAIL PKPushRegistry regression check\n");
				++failures;
			}
			[reg release];
			dispatch_release(q);
		}

		if (dlclose(h) != 0) {
			const char *err = dlerror();
			printf("FAIL dlclose PushKit: %s\n", err ? err : "(unknown)");
			++failures;
		}
		if (failures != 0) {
			printf("FAIL PushKit: %d failure(s)\n", failures);
			return 1;
		}
		printf("PASS PushKit: 18 exports + stub/regression ok\n");
		return 0;
	}
}
