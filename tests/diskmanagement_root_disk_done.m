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

int main(void)
{
#if !__has_feature(objc_arc)
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
#endif

	int saved_stderr = dup(STDERR_FILENO);
	int pipefd[2] = { -1, -1 };
	CHECK(saved_stderr >= 0);
	CHECK(pipe(pipefd) == 0);
	if (saved_stderr >= 0 && pipefd[1] >= 0) {
		fflush(stderr);
		CHECK(dup2(pipefd[1], STDERR_FILENO) >= 0);
		close(pipefd[1]);
		pipefd[1] = -1;
	}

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
		CHECK([manager defaultDASession] == session);

		err = -1;
		DADiskRef rootDisk = [manager copyRootDisk:&err];
		CHECK(rootDisk != NULL);
		CHECK(err == 0);
		if (rootDisk) {
			CHECK(DADiskGetBSDName(rootDisk) != NULL);
			CFRelease(rootDisk);
		}

		DADiskRef rootNullErr = [manager copyRootDisk:NULL];
		CHECK(rootNullErr != NULL);
		if (rootNullErr)
			CFRelease(rootNullErr);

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
		CFRelease(session);
		[manager done];
		CHECK([manager defaultDASession] == NULL);
	}

#if !__has_feature(objc_arc)
	[manager release];
#endif

	if (saved_stderr >= 0) {
		fflush(stderr);
		dup2(saved_stderr, STDERR_FILENO);
		close(saved_stderr);
		saved_stderr = -1;
	}
	if (pipefd[0] >= 0) {
		char errbuf[4096];
		size_t total = 0;
		ssize_t n;
		while (total + 1 < sizeof(errbuf) && (n = read(pipefd[0], errbuf + total, sizeof(errbuf) - 1 - total)) > 0) {
			total += (size_t)n;
		}
		errbuf[total] = '\0';
		close(pipefd[0]);
		pipefd[0] = -1;
		CHECK(strstr(errbuf, "Stub called:") == NULL);
	}

#if !__has_feature(objc_arc)
	[pool release];
#endif
	printf(failures ? "FAILED (%d)\n" : "PASS\n", failures);
	return failures != 0;
}
