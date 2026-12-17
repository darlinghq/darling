/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

#import <Foundation/Foundation.h>
#import <dispatch/dispatch.h>
#include <dlfcn.h>
#include <objc/message.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

@protocol MADownloadOptionsTest <NSObject>
- (BOOL)allowsExpensiveAccess;
- (void)setAllowsExpensiveAccess:(BOOL)allows;
- (NSInteger)timeoutIntervalForResource;
- (void)setTimeoutIntervalForResource:(NSInteger)timeout;
- (NSMutableDictionary<NSString *, id> *)additionalServerParams;
- (void)setAdditionalServerParams:(NSMutableDictionary<NSString *, id> *)params;
- (BOOL)discretionary;
- (void)setDiscretionary:(BOOL)discretionary;
- (BOOL)allowsCellularAccess;
- (void)setAllowsCellularAccess:(BOOL)allows;
@end

static int fail = 0;

static void expect(BOOL ok, const char *what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok) {
		fail = 1;
	}
}

static BOOL checkNoStubCalled(int readFd)
{
	char buf[8192];
	size_t used = 0;
	ssize_t n;

	while (used + 1 < sizeof(buf) && (n = read(readFd, buf + used, sizeof(buf) - 1 - used)) > 0) {
		used += (size_t)n;
	}
	buf[used] = '\0';
	if (used > 0) {
		fwrite(buf, 1, used, stderr);
	}
	BOOL clean = strstr(buf, "Stub called:") == NULL;
	while ((n = read(readFd, buf, sizeof(buf) - 1)) > 0) {
		buf[n] = '\0';
		fwrite(buf, 1, (size_t)n, stderr);
		if (strstr(buf, "Stub called:") != NULL) {
			clean = NO;
		}
	}
	return clean;
}

int main(int argc, char **argv)
{
	int pipefd[2] = { -1, -1 };
	int savedStderr = -1;
	BOOL capturedStderr = NO;

	if (pipe(pipefd) == 0) {
		fflush(stderr);
		savedStderr = dup(STDERR_FILENO);
		if (savedStderr >= 0 && dup2(pipefd[1], STDERR_FILENO) >= 0) {
			capturedStderr = YES;
		}
		close(pipefd[1]);
		if (!capturedStderr) {
			close(pipefd[0]);
			if (savedStderr >= 0) {
				close(savedStderr);
			}
		}
	}

	@autoreleasepool {
		do {
			const char *fwPath = (argc > 1 && argv[1][0] != '\0')
				? argv[1]
				: "/System/Library/PrivateFrameworks/MobileAsset.framework/MobileAsset";
			void *handle = dlopen(fwPath, RTLD_NOW);
			expect(handle != NULL, "MobileAsset framework loads");
			if (!handle) {
				fprintf(stderr, "dlopen(%s) failed: %s\n", fwPath, dlerror());
				break;
			}

			Class optsCls = NSClassFromString(@"MADownloadOptions");
			Class assetCls = NSClassFromString(@"MAAsset");
			expect(optsCls != Nil, "MADownloadOptions class exists");
			expect(assetCls != Nil, "MAAsset class exists");
			if (!optsCls || !assetCls) {
				break;
			}

			const char *optSelectors[] = {
				"allowsExpensiveAccess",
				"setAllowsExpensiveAccess:",
				"timeoutIntervalForResource",
				"setTimeoutIntervalForResource:",
				"additionalServerParams",
				"setAdditionalServerParams:",
				"discretionary",
				"setDiscretionary:",
				"allowsCellularAccess",
				"setAllowsCellularAccess:",
			};
			for (size_t i = 0; i < sizeof(optSelectors) / sizeof(optSelectors[0]); i++) {
				SEL sel = sel_registerName(optSelectors[i]);
				BOOL ok = [optsCls instancesRespondToSelector:sel] && class_getInstanceMethod(optsCls, sel) != NULL;
				expect(ok, optSelectors[i]);
			}

			id<MADownloadOptionsTest> opts = (id<MADownloadOptionsTest>)[(id)[optsCls alloc] init];
			expect(opts != nil, "MADownloadOptions init succeeds");
			if (!opts) {
				break;
			}

			expect([opts allowsExpensiveAccess] == YES, "default allowsExpensiveAccess == YES");
			expect([opts timeoutIntervalForResource] == -1, "default timeoutIntervalForResource == -1");
			expect([opts additionalServerParams] == nil, "default additionalServerParams == nil");
			expect([opts discretionary] == YES, "default discretionary == YES");
			expect([opts allowsCellularAccess] == NO, "default allowsCellularAccess == NO");

			[opts setAllowsExpensiveAccess:NO];
			expect([opts allowsExpensiveAccess] == NO, "allowsExpensiveAccess roundtrips NO");
			[opts setAllowsExpensiveAccess:YES];
			expect([opts allowsExpensiveAccess] == YES, "allowsExpensiveAccess roundtrips YES");

			[opts setTimeoutIntervalForResource:123];
			expect([opts timeoutIntervalForResource] == 123, "timeoutIntervalForResource roundtrips 123");
			[opts setTimeoutIntervalForResource:-1];
			expect([opts timeoutIntervalForResource] == -1, "timeoutIntervalForResource roundtrips -1");

			[opts setDiscretionary:NO];
			expect([opts discretionary] == NO, "discretionary roundtrips NO");
			[opts setDiscretionary:YES];
			expect([opts discretionary] == YES, "discretionary roundtrips YES");

			[opts setAllowsCellularAccess:YES];
			expect([opts allowsCellularAccess] == YES, "allowsCellularAccess roundtrips YES");
			[opts setAllowsCellularAccess:NO];
			expect([opts allowsCellularAccess] == NO, "allowsCellularAccess roundtrips NO");

			NSMutableDictionary *mut = [[NSMutableDictionary alloc] initWithObjectsAndKeys:@"v", @"k", nil];
			[opts setAdditionalServerParams:mut];
			[mut setObject:@"v2" forKey:@"k2"];
			NSMutableDictionary *readBack = [opts additionalServerParams];
			expect(readBack == mut, "additionalServerParams retains input (samePtr == YES)");
			expect([readBack count] == 2 && [[readBack objectForKey:@"k2"] isEqualToString:@"v2"],
			       "additionalServerParams reflects external mutation");
			[mut release];

			expect([[opts additionalServerParams] count] == 2,
			       "additionalServerParams stays retained after caller release");
			[opts setAdditionalServerParams:nil];
			expect([opts additionalServerParams] == nil, "additionalServerParams resets to nil");

			SEL catSel = sel_registerName("startCatalogDownload:options:completionWithError:");
			expect([assetCls respondsToSelector:catSel] && class_getClassMethod(assetCls, catSel) != NULL,
			       "+MAAsset responds to startCatalogDownload:options:completionWithError:");
			expect(![assetCls instancesRespondToSelector:catSel] && class_getInstanceMethod(assetCls, catSel) == NULL,
			       "-MAAsset does not respond to startCatalogDownload:options:completionWithError:");

			void (*sendCatalogDownload)(id, SEL, NSString *, id, void (^)(NSInteger, NSError *)) =
				(void (*)(id, SEL, NSString *, id, void (^)(NSInteger, NSError *)))objc_msgSend;
			sendCatalogDownload(assetCls, catSel, @"com.apple.MobileAsset.Test", nil, nil);
			expect(YES, "+MAAsset startCatalogDownload with nil completion does not crash");

			dispatch_semaphore_t sem = dispatch_semaphore_create(0);
			__block NSInteger callbackCount = 0;
			__block NSInteger gotResult = 0;
			__block NSError *gotError = nil;
			sendCatalogDownload(assetCls, catSel, @"com.apple.MobileAsset.Test", opts,
				^(NSInteger result, NSError *error) {
					callbackCount++;
					gotResult = result;
					gotError = [error retain];
					dispatch_semaphore_signal(sem);
				});

			long waited = dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC));
			expect(waited == 0, "startCatalogDownload completion fires asynchronously");
			expect(callbackCount == 1, "startCatalogDownload completion fires once");
			expect(gotResult != 0, "startCatalogDownload reports non-zero error MADownloadResult");
			expect(gotError != nil && [[gotError domain] isEqualToString:@"MAErrorDomain"],
			       "startCatalogDownload passes non-nil MAErrorDomain NSError");

			[gotError release];
			dispatch_release(sem);
			[opts release];
		} while (0);
	}

	if (capturedStderr) {
		fflush(stderr);
		dup2(savedStderr, STDERR_FILENO);
		close(savedStderr);
		expect(checkNoStubCalled(pipefd[0]), "zero Stub called: messages emitted");
		close(pipefd[0]);
	}

	return fail;
}
