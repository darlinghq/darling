// CFLAGS: -fno-objc-arc -F/System/Library/PrivateFrameworks -framework DiskManagement -framework DiskArbitration -framework Foundation
/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Darling Team
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

#import <DiskArbitration/DiskArbitration.h>
#import <DiskManagement/DiskManagement.h>
#import <Foundation/Foundation.h>
#import <objc/runtime.h>

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int failures;

#define CHECK(cond) do { \
	if (!(cond)) { \
		printf("FAIL line %d: %s\n", __LINE__, #cond); \
		failures++; \
	} \
} while (0)

static void run_checks(void)
{
	DMManager *manager = [[DMManager alloc] init];
	CHECK(manager != nil);
	CHECK([manager respondsToSelector:@selector(copyRootDisk:)]);
	CHECK([manager respondsToSelector:@selector(done)]);

	Method mCopyRoot = class_getInstanceMethod([DMManager class], @selector(copyRootDisk:));
	Method mDone = class_getInstanceMethod([DMManager class], @selector(done));
	CHECK(mCopyRoot != NULL);
	CHECK(mDone != NULL);
#ifdef __LP64__
	const char *copyRootTypes = mCopyRoot ? method_getTypeEncoding(mCopyRoot) : NULL;
	const char *doneTypes = mDone ? method_getTypeEncoding(mDone) : NULL;
	CHECK(copyRootTypes != NULL && strcmp(copyRootTypes, "^{__DADisk=}24@0:8^i16") == 0);
	CHECK(doneTypes != NULL && strcmp(doneTypes, "v16@0:8") == 0);
#endif

	CHECK([manager defaultDASession] == NULL);

	int err = 12345;
	DADiskRef freshDisk = [manager copyRootDisk:&err];
	CHECK(freshDisk == NULL);
	CHECK(err == -69807);
	if (freshDisk)
		CFRelease(freshDisk);

	DADiskRef freshNullErr = [manager copyRootDisk:NULL];
	CHECK(freshNullErr == NULL);
	if (freshNullErr)
		CFRelease(freshNullErr);

	[manager done];
	CHECK([manager defaultDASession] == NULL);

	DASessionRef session = DASessionCreate(kCFAllocatorDefault);
	CHECK(session != NULL);
	if (session) {
		[manager setDefaultDASession:session];
		[manager setDefaultDASession:session];
		CHECK([manager defaultDASession] == session);

		CFURLRef expectedURL = CFURLCreateWithFileSystemPath(kCFAllocatorDefault, CFSTR("/"), kCFURLPOSIXPathStyle, true);
		DADiskRef expectedDisk = expectedURL ? DADiskCreateFromVolumePath(kCFAllocatorDefault, session, expectedURL) : NULL;
		if (expectedURL)
			CFRelease(expectedURL);

		err = -1;
		DADiskRef rootDisk = [manager copyRootDisk:&err];
		DADiskRef rootNullErr = [manager copyRootDisk:NULL];
		if (expectedDisk) {
			CHECK(rootDisk != NULL);
			CHECK(err == 0);
			if (rootDisk)
				CHECK(DADiskGetBSDName(rootDisk) != NULL && strcmp(DADiskGetBSDName(rootDisk), DADiskGetBSDName(expectedDisk)) == 0);
			CHECK(rootNullErr != NULL);
		} else {
			CHECK(rootDisk == NULL);
			CHECK(err == -69808);
			CHECK(rootNullErr == NULL);
		}
		if (rootDisk)
			CFRelease(rootDisk);
		if (rootNullErr)
			CFRelease(rootNullErr);

		[manager setDefaultDASession:NULL];
		CHECK([manager defaultDASession] == NULL);
		err = 12345;
		DADiskRef clearedDisk = [manager copyRootDisk:&err];
		CHECK(clearedDisk == NULL);
		CHECK(err == -69807);
		if (clearedDisk)
			CFRelease(clearedDisk);

		[manager setDefaultDASession:session];
		CHECK([manager defaultDASession] == session);

		[manager done];
		[manager done];
		CHECK([manager defaultDASession] == NULL);

		err = 12345;
		DADiskRef postDoneDisk = [manager copyRootDisk:&err];
		CHECK(postDoneDisk == NULL);
		CHECK(err == -69807);
		if (postDoneDisk)
			CFRelease(postDoneDisk);

		DADiskRef postDoneNullErr = [manager copyRootDisk:NULL];
		CHECK(postDoneNullErr == NULL);
		if (postDoneNullErr)
			CFRelease(postDoneNullErr);

		[manager setDefaultDASession:session];
		CHECK([manager defaultDASession] == session);
		[manager done];
		CHECK([manager defaultDASession] == NULL);

		DMManager *noDoneManager = [[DMManager alloc] init];
		CHECK(noDoneManager != nil);
		[noDoneManager setDefaultDASession:session];
		CFRelease(session);
		CHECK([noDoneManager defaultDASession] != NULL);
		err = -1;
		DADiskRef retainedDisk = [noDoneManager copyRootDisk:&err];
		if (expectedDisk) {
			CHECK(retainedDisk != NULL);
			CHECK(err == 0);
			CFRelease(expectedDisk);
		} else {
			CHECK(retainedDisk == NULL);
			CHECK(err == -69808);
		}
		if (retainedDisk)
			CFRelease(retainedDisk);
#if !__has_feature(objc_arc)
		[noDoneManager release];
#endif
	}

#if !__has_feature(objc_arc)
	[manager release];
#endif
}

int main(void)
{
#if !__has_feature(objc_arc)
	NSAutoreleasePool *outerPool = [[NSAutoreleasePool alloc] init];
#endif

	int saved_stderr = dup(STDERR_FILENO);
	int pipefd[2] = { -1, -1 };
	CHECK(saved_stderr >= 0);
	if (saved_stderr >= 0) {
		if (pipe(pipefd) == 0) {
			fflush(stderr);
			if (dup2(pipefd[1], STDERR_FILENO) < 0) {
				CHECK(0);
				close(pipefd[0]);
				pipefd[0] = -1;
			}
			close(pipefd[1]);
			pipefd[1] = -1;
		} else {
			CHECK(0);
			pipefd[0] = -1;
			pipefd[1] = -1;
		}
	}

#if !__has_feature(objc_arc)
	NSAutoreleasePool *innerPool = [[NSAutoreleasePool alloc] init];
	run_checks();
	[innerPool release];
#else
	@autoreleasepool {
		run_checks();
	}
#endif

	if (saved_stderr >= 0) {
		fflush(stderr);
		dup2(saved_stderr, STDERR_FILENO);
		close(saved_stderr);
		saved_stderr = -1;
	}
	if (pipefd[0] >= 0) {
		static const char kNeedle[] = "Stub called:";
		const size_t keep = sizeof(kNeedle) - 2;
		char buf[512];
		size_t carry = 0;
		BOOL sawStub = NO;
		for (;;) {
			ssize_t n = read(pipefd[0], buf + carry, sizeof(buf) - 1 - carry);
			if (n < 0) {
				if (errno == EINTR)
					continue;
				CHECK(0);
				break;
			}
			if (n == 0)
				break;
			size_t len = carry + (size_t)n;
			buf[len] = '\0';
			if (strstr(buf, kNeedle) != NULL)
				sawStub = YES;
			if (len > keep) {
				memmove(buf, buf + len - keep, keep);
				carry = keep;
			} else {
				carry = len;
			}
		}
		close(pipefd[0]);
		pipefd[0] = -1;
		CHECK(!sawStub);
	}

#if !__has_feature(objc_arc)
	[outerPool release];
#endif
	printf(failures ? "FAILED (%d)\n" : "PASS\n", failures);
	return failures != 0;
}
