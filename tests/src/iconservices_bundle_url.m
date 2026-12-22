// CFLAGS: -fno-objc-arc -F/System/Library/PrivateFrameworks -framework IconServices -framework Foundation
/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Darling Developers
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

#import <Foundation/Foundation.h>
#import <IconServices/ISIcon.h>
#import <IconServices/ISIconFactory.h>
#import <IconServices/ISConcreteIcon.h>
#import <IconServices/ISBundleIcon.h>
#import <IconServices/ISTagIcon.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int failures = 0;

#define CHECK(cond) do { \
	if (!(cond)) { \
		printf("FAIL line %d: %s\n", __LINE__, #cond); \
		failures++; \
	} \
} while (0)

static void run_icon_tests(void)
{
	NSURL *calcURL = [NSURL fileURLWithPath:@"/System/Applications/Calculator.app"];
	NSURL *nonexistentURL = [NSURL fileURLWithPath:@"/tmp/nonexistent-iconservices-test.app"];
	NSString *appType = @"com.apple.application-bundle";

	CHECK(![ISIcon instancesRespondToSelector:@selector(initWithBundleURL:type:)]);
	CHECK(![ISIcon instancesRespondToSelector:@selector(initWithURL:)]);

	id factory = [ISIcon alloc];
	CHECK(factory != nil);
	CHECK([factory class] == [ISIconFactory class]);
	CHECK([factory isKindOfClass:[ISIcon class]]);
	CHECK([factory respondsToSelector:@selector(initWithBundleURL:type:)]);
	CHECK([factory respondsToSelector:@selector(initWithURL:)]);

	ISBundleIcon *iconCalcNil = (ISBundleIcon *)[factory initWithBundleURL:calcURL type:nil];
	CHECK(iconCalcNil != nil);
	CHECK([iconCalcNil class] == [ISBundleIcon class]);
	CHECK([iconCalcNil isKindOfClass:[ISConcreteIcon class]]);
	CHECK([iconCalcNil isKindOfClass:[ISIcon class]]);
	CHECK([iconCalcNil.url isEqual:calcURL]);
	CHECK([[iconCalcNil URL] isEqual:calcURL]);
	CHECK(iconCalcNil.type == nil);

	NSMutableString *mutableType = [[NSMutableString alloc] initWithString:appType];
	ISBundleIcon *iconCalcTyped = (ISBundleIcon *)[[ISIcon alloc] initWithBundleURL:calcURL type:mutableType];
	[mutableType setString:@"com.apple.mutated"];
	[mutableType release];

	CHECK(iconCalcTyped != nil);
	CHECK([iconCalcTyped class] == [ISBundleIcon class]);
	CHECK([iconCalcTyped.url isEqual:calcURL]);
	CHECK([iconCalcTyped.type isEqualToString:appType]);
	CHECK(![iconCalcNil isEqual:iconCalcTyped]);
	CHECK([iconCalcNil hash] != [iconCalcTyped hash]);

	NSMutableString *calcPathCopy = [[NSMutableString alloc] initWithString:@"/System/Applications/Calculator.app"];
	NSURL *calcURL2 = [[NSURL alloc] initFileURLWithPath:calcPathCopy];
	[calcPathCopy release];
	CHECK(calcURL != calcURL2);
	ISBundleIcon *iconCalcDistinctURL = (ISBundleIcon *)[[ISIcon alloc] initWithBundleURL:calcURL2 type:appType];
	CHECK(iconCalcDistinctURL != nil);
	CHECK([iconCalcDistinctURL isEqual:iconCalcTyped]);
	CHECK([iconCalcDistinctURL hash] == [iconCalcTyped hash]);
	[iconCalcDistinctURL release];
	[calcURL2 release];

	ISBundleIcon *iconNonexistent = (ISBundleIcon *)[[ISIcon alloc] initWithBundleURL:nonexistentURL type:nil];
	CHECK(iconNonexistent != nil);
	CHECK([iconNonexistent class] == [ISBundleIcon class]);
	CHECK([iconNonexistent.url isEqual:nonexistentURL]);
	CHECK(iconNonexistent.type == nil);
	CHECK(![iconNonexistent isEqual:iconCalcNil]);
	CHECK([iconNonexistent hash] != [iconCalcNil hash]);

	ISBundleIcon *iconNilNil = (ISBundleIcon *)[[ISIcon alloc] initWithBundleURL:nil type:nil];
	CHECK(iconNilNil != nil);
	CHECK([iconNilNil class] == [ISBundleIcon class]);
	CHECK(iconNilNil.url == nil);
	CHECK(iconNilNil.type == nil);
	CHECK(![iconNilNil isEqual:iconCalcNil]);
	CHECK(![iconNilNil isEqual:iconNonexistent]);
	CHECK([iconNilNil hash] != [iconCalcNil hash]);
	CHECK([iconNilNil hash] != [iconNonexistent hash]);

	ISBundleIcon *iconNilTyped = (ISBundleIcon *)[[ISIcon alloc] initWithBundleURL:nil type:appType];
	CHECK(iconNilTyped != nil);
	CHECK([iconNilTyped class] == [ISBundleIcon class]);
	CHECK(iconNilTyped.url == nil);
	CHECK([iconNilTyped.type isEqualToString:appType]);
	CHECK(![iconNilTyped isEqual:iconNilNil]);
	CHECK([iconNilTyped hash] != [iconNilNil hash]);

	ISBundleIcon *direct = [[ISBundleIcon alloc] initWithBundleURL:calcURL type:appType];
	CHECK(direct != nil);
	CHECK([direct class] == [ISBundleIcon class]);
	CHECK([direct isEqual:iconCalcTyped]);
	CHECK([direct hash] == [iconCalcTyped hash]);
	CHECK(![direct isEqual:@"not-an-icon"]);

	ISBundleIcon *copied = [direct copy];
	CHECK(copied != nil);
	CHECK([copied isEqual:direct]);
	CHECK([copied hash] == [direct hash]);
	[copied release];

	ISBundleIcon *nilCopy1 = (ISBundleIcon *)[[ISIcon alloc] initWithBundleURL:nil type:nil];
	CHECK([nilCopy1 isEqual:iconNilNil]);
	CHECK([nilCopy1 hash] == [iconNilNil hash]);
	[nilCopy1 release];

	NSString *tmpDir = [NSTemporaryDirectory() stringByAppendingPathComponent:
		[NSString stringWithFormat:@"isicon-test-%d.app", (int)getpid()]];
	NSError *mkdirErr = nil;
	BOOL created = [[NSFileManager defaultManager] createDirectoryAtPath:tmpDir
											 withIntermediateDirectories:YES
															  attributes:nil
																   error:&mkdirErr];
	CHECK(created && mkdirErr == nil);
	if (created) {
		NSURL *tmpURL = [NSURL fileURLWithPath:tmpDir];
		id dirIcon = [[ISIcon alloc] initWithURL:tmpURL];
		CHECK(dirIcon != nil);
		CHECK([dirIcon class] == [ISBundleIcon class]);
		[dirIcon release];
		[[NSFileManager defaultManager] removeItemAtPath:tmpDir error:nil];
	}

	NSString *tmpFile = [NSTemporaryDirectory() stringByAppendingPathComponent:
		[NSString stringWithFormat:@"isicon-test-%d.txt", (int)getpid()]];
	BOOL fileCreated = [[NSFileManager defaultManager] createFileAtPath:tmpFile
															   contents:[NSData data]
															 attributes:nil];
	CHECK(fileCreated);
	if (fileCreated) {
		NSURL *tmpFileURL = [NSURL fileURLWithPath:tmpFile];
		ISTagIcon *fileIcon = (ISTagIcon *)[[ISIcon alloc] initWithURL:tmpFileURL];
		CHECK(fileIcon != nil);
		CHECK([fileIcon class] == [ISTagIcon class]);
		CHECK([fileIcon.tag isEqualToString:@"txt"]);
		[fileIcon release];
		unlink([tmpFile fileSystemRepresentation]);
	}

	ISTagIcon *tagIcon = (ISTagIcon *)[[ISIcon alloc] initWithURL:nonexistentURL];
	CHECK(tagIcon != nil);
	CHECK([tagIcon class] == [ISTagIcon class]);
	CHECK([tagIcon isKindOfClass:[ISIcon class]]);
	CHECK([tagIcon.tag isEqualToString:@"app"]);

	NSMutableString *appTagCopy = [[NSMutableString alloc] initWithString:@"app"];
	ISTagIcon *tagIconCopyInput = [[ISTagIcon alloc] initWithTag:appTagCopy];
	[appTagCopy setString:@"mutated"];
	[appTagCopy release];
	CHECK([tagIconCopyInput.tag isEqualToString:@"app"]);
	CHECK([tagIcon isEqual:tagIconCopyInput]);
	CHECK([tagIcon hash] == [tagIconCopyInput hash]);

	ISTagIcon *tagCopy = [tagIcon copy];
	CHECK(tagCopy != nil);
	CHECK([tagCopy isEqual:tagIcon]);
	CHECK([tagCopy hash] == [tagIcon hash]);
	[tagCopy release];

	ISTagIcon *tagOther = [[ISTagIcon alloc] initWithTag:@"txt"];
	CHECK(![tagIcon isEqual:tagOther]);
	CHECK([tagIcon hash] != [tagOther hash]);

	ISTagIcon *tagNilFromURL = (ISTagIcon *)[[ISIcon alloc] initWithURL:nil];
	CHECK(tagNilFromURL != nil);
	CHECK([tagNilFromURL class] == [ISTagIcon class]);
	CHECK(tagNilFromURL.tag == nil);
	ISTagIcon *tagNilDirect = [[ISTagIcon alloc] initWithTag:nil];
	CHECK([tagNilFromURL isEqual:tagNilDirect]);
	CHECK([tagNilFromURL hash] == [tagNilDirect hash]);
	CHECK(![tagNilFromURL isEqual:tagIcon]);
	CHECK([tagNilFromURL hash] != [tagIcon hash]);
	[tagNilDirect release];
	[tagNilFromURL release];
	[tagOther release];
	[tagIconCopyInput release];
	[tagIcon release];

	for (int i = 0; i < 1000; i++) {
		@autoreleasepool {
			id iterIcon = [[ISIcon alloc] initWithBundleURL:calcURL type:appType];
			id iterCopy = [iterIcon copy];
			CHECK([iterIcon isEqual:iterCopy]);
			[iterCopy release];
			[iterIcon release];
		}
	}

	[direct release];
	[iconNilTyped release];
	[iconNilNil release];
	[iconNonexistent release];
	[iconCalcTyped release];
	[iconCalcNil release];
}

int main(void)
{
	@autoreleasepool {
		int pipefd[2];
		int savedStderr = -1;
		BOOL captured = (pipe(pipefd) == 0);
		if (captured) {
			savedStderr = dup(STDERR_FILENO);
			if (savedStderr < 0 || dup2(pipefd[1], STDERR_FILENO) < 0) {
				close(pipefd[0]);
				close(pipefd[1]);
				if (savedStderr >= 0) {
					close(savedStderr);
				}
				captured = NO;
			} else {
				close(pipefd[1]);
			}
		}

		@autoreleasepool {
			run_icon_tests();
		}
		fflush(stderr);

		if (captured) {
			dup2(savedStderr, STDERR_FILENO);
			close(savedStderr);

			const char *needle = "Stub called:";
			const size_t needleLen = strlen(needle);
			char buf[4096];
			size_t carry = 0;
			BOOL stubTriggered = NO;

			for (;;) {
				ssize_t n = read(pipefd[0], buf + carry, sizeof(buf) - 1 - carry);
				if (n < 0) {
					if (errno == EINTR) {
						continue;
					}
					break;
				}
				if (n == 0) {
					break;
				}
				size_t total = carry + (size_t)n;
				buf[total] = '\0';
				if (!stubTriggered && strstr(buf, needle) != NULL) {
					stubTriggered = YES;
					printf("FAIL: stub forwarding triggered: %s\n", buf);
				}
				if (total >= needleLen - 1) {
					carry = needleLen - 1;
					memmove(buf, buf + total - carry, carry);
				} else {
					carry = total;
				}
			}
			close(pipefd[0]);
			if (stubTriggered) {
				failures++;
			}
		}
	}
	printf("iconservices_bundle_url: %s (%d failures)\n", failures ? "FAIL" : "PASS", failures);
	return failures ? 1 : 0;
}
