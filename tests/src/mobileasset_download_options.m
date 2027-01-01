// CFLAGS: -fno-objc-arc -F/System/Library/PrivateFrameworks -framework MobileAsset -framework Foundation
// Regression test for MobileAsset MADownloadOptions and +[MAAsset startCatalogDownload:options:completionWithError:].
#import <Foundation/Foundation.h>
#import <MobileAsset/MAAsset.h>
#import <MobileAsset/MADownloadOptions.h>
#import <dispatch/dispatch.h>
#include <objc/runtime.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static int fail = 0;

static void expect(BOOL ok, const char *what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok) {
		fail = 1;
	}
}

@interface MADeallocCanary : NSObject {
@private
	_Atomic int *_counter;
}
- (instancetype)initWithCounter:(_Atomic int *)counter;
@end

@implementation MADeallocCanary

- (instancetype)initWithCounter:(_Atomic int *)counter
{
	self = [super init];
	if (self) {
		_counter = counter;
	}
	return self;
}

- (void)dealloc
{
	if (_counter) {
		atomic_fetch_add(_counter, 1);
	}
	[super dealloc];
}

@end

static BOOL checkNoStubCalled(int readFd)
{
	static const char needle[] = "Stub called:";
	const size_t overlap = sizeof(needle) - 2;
	char buf[8192];
	size_t carry = 0;
	BOOL clean = YES;
	ssize_t n;

	while ((n = read(readFd, buf + carry, sizeof(buf) - 1 - carry)) > 0) {
		fwrite(buf + carry, 1, (size_t)n, stderr);
		size_t total = carry + (size_t)n;
		buf[total] = '\0';
		if (strstr(buf, needle) != NULL) {
			clean = NO;
		}
		if (total > overlap) {
			memmove(buf, buf + total - overlap, overlap);
			carry = overlap;
		} else {
			carry = total;
		}
	}
	return clean;
}

static void verifyCatalogDownload(NSString *assetType, MADownloadOptions *options, const char *label)
{
	dispatch_semaphore_t sem = dispatch_semaphore_create(0);
	__block NSInteger callbackCount = 0;
	__block BOOL offMainThread = NO;
	__block MADownloadResult gotResult = MADownloadSuccessful;
	__block NSError *gotError = nil;

	[MAAsset startCatalogDownload:assetType
	                      options:options
	          completionWithError:^(MADownloadResult result, NSError *error) {
		callbackCount++;
		offMainThread = ![NSThread isMainThread];
		gotResult = result;
		gotError = [error retain];
		dispatch_semaphore_signal(sem);
	}];

	long waited = dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC));
	expect(waited == 0, label);
	if (waited == 0) {
		expect(callbackCount == 1, "startCatalogDownload completion fires once");
		expect(offMainThread, "startCatalogDownload completion runs off main thread");
		expect(gotResult == MADownloadDaemonNotReady && gotResult != MADownloadSuccessful,
		       "startCatalogDownload reports MADownloadDaemonNotReady");
		expect(gotError != nil && [[gotError domain] isEqualToString:@"MAErrorDomain"],
		       "startCatalogDownload passes non-nil MAErrorDomain NSError");
		[gotError release];
		dispatch_release(sem);
	}
}

int main(void)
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
			Class optsCls = [MADownloadOptions class];
			Class assetCls = [MAAsset class];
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

			MADownloadOptions *opts = [[MADownloadOptions alloc] init];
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

			_Atomic int canaryDeallocs = 0;
			@autoreleasepool {
				MADownloadOptions *deallocOpts = [[MADownloadOptions alloc] init];
				MADeallocCanary *canary = [[MADeallocCanary alloc] initWithCounter:&canaryDeallocs];
				NSMutableDictionary *canaryDict = [[NSMutableDictionary alloc] initWithObjectsAndKeys:canary, @"canary", nil];
				[deallocOpts setAdditionalServerParams:canaryDict];
				[canary release];
				[canaryDict release];
				expect(atomic_load(&canaryDeallocs) == 0,
				       "canary remains alive while owned by MADownloadOptions");
				[deallocOpts release];
			}
			expect(atomic_load(&canaryDeallocs) == 1,
			       "MADownloadOptions -dealloc releases additionalServerParams without nil reset");

			SEL catSel = sel_registerName("startCatalogDownload:options:completionWithError:");
			expect([assetCls respondsToSelector:catSel] && class_getClassMethod(assetCls, catSel) != NULL,
			       "+MAAsset responds to startCatalogDownload:options:completionWithError:");
			expect(![assetCls instancesRespondToSelector:catSel] && class_getInstanceMethod(assetCls, catSel) == NULL,
			       "-MAAsset does not respond to startCatalogDownload:options:completionWithError:");

			[MAAsset startCatalogDownload:@"com.apple.MobileAsset.Test" options:nil completionWithError:nil];
			expect(YES, "+MAAsset startCatalogDownload with nil completion does not crash");

			verifyCatalogDownload(@"com.apple.MobileAsset.Test", opts,
			                      "startCatalogDownload completion fires asynchronously");
			verifyCatalogDownload(nil, nil,
			                      "startCatalogDownload with nil assetType and options fires completion");

			[opts setTimeoutIntervalForResource:1];
			const uint64_t start = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
			verifyCatalogDownload(@"com.apple.MobileAsset.Test", opts,
			                      "startCatalogDownload with a timeout fires completion");
			expect(clock_gettime_nsec_np(CLOCK_UPTIME_RAW) - start >= NSEC_PER_SEC,
			       "startCatalogDownload fails no earlier than timeoutIntervalForResource");

			[opts setTimeoutIntervalForResource:NSIntegerMax];
			__block _Atomic int early = 0;
			[MAAsset startCatalogDownload:@"com.apple.MobileAsset.Test"
			                      options:opts
			          completionWithError:^(MADownloadResult result, NSError *error) {
				atomic_fetch_add(&early, 1);
			}];
			usleep(300000);
			expect(atomic_load(&early) == 0, "startCatalogDownload with a huge timeout does not fail at once");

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
