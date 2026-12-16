// CFLAGS: -framework CoreFoundation -framework CoreServices
//
// FSEvents sinceWhen / kFSEventStreamEventFlagHistoryDone:
// - FSEventStreamGetLatestEventId returns sinceWhen before the stream starts;
// - sinceWhen == kFSEventStreamEventIdSinceNow delivers no HistoryDone event;
// - sinceWhen == FSEventsGetCurrentEventId() delivers HistoryDone immediately
//   (without waiting for latency), with the watched path (no trailing slash),
//   updating FSEventStreamGetLatestEventId before the callback runs;
// - Stop followed by Start does not deliver HistoryDone a second time;
// - UseCFTypes and UseCFTypes | UseExtendedData wrap the HistoryDone path as
//   CFStringRef / CFDictionaryRef ({ "path": <watched path> });
// - Where the system keeps no persistent event log (FSEventsCopyUUIDForDevice
//   returns NULL), a mismatched sinceWhen (0 or out-of-range) emits
//   MustScanSubDirs for each watched root before HistoryDone;
// - Invalidating a started history stream before delivery invokes no callback
//   and releases the stream context cleanly.
// Matches black-box observation on macOS 26.1.
#include <CoreServices/CoreServices.h>
#include <dispatch/dispatch.h>
#include <fcntl.h>
#include <ftw.h>
#include <limits.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <unistd.h>

static int g_failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void on_alarm(int sig) { (void) sig; printf("FAIL: timed out\n"); fflush(stdout); _exit(2); }

static int remove_entry(const char* path, const struct stat* st, int type, struct FTW* ftw)
{
	(void) st; (void) type; (void) ftw;
	remove(path);
	return 0;
}

static int mount_points_of(dev_t device, char* first, size_t size)
{
	struct statfs* mounts = NULL;
	int count = getmntinfo(&mounts, MNT_NOWAIT), found = 0;
	for (int i = 0; i < count; i++)
	{
		struct stat st;
		if (stat(mounts[i].f_mntonname, &st) == 0 && st.st_dev == device)
		{
			if (found == 0) snprintf(first, size, "%s", mounts[i].f_mntonname);
			found++;
		}
	}
	return found;
}

typedef struct {
	int callbacks, historyDoneCount, historyDoneExactFlags, mustScanCount;
	int mustScanBeforeHistoryDone, liveEvents, sawPathMatch, sawSecondRootScan;
	int sawCFString, sawCFDict, stopRunLoopOnHistoryDone;
	FSEventStreamCreateFlags createFlags;
	const char *expectedPath, *secondExpectedPath;
	FSEventStreamEventId historyDoneId, latestInHistoryDoneCb;
	dispatch_semaphore_t historySem, liveSem;
} HistCtx;

static void hist_cb(ConstFSEventStreamRef stream, void* info, size_t count, void* eventPaths,
	const FSEventStreamEventFlags flags[], const FSEventStreamEventId ids[])
{
	HistCtx* ctx = (HistCtx*) info;
	ctx->callbacks++;
	FSEventStreamEventId latest = FSEventStreamGetLatestEventId(stream);

	for (size_t i = 0; i < count; i++)
	{
		char pathBuf[PATH_MAX] = "";
		if (ctx->createFlags & kFSEventStreamCreateFlagUseCFTypes)
		{
			CFArrayRef arr = (CFArrayRef) eventPaths;
			CFTypeRef elem = (arr && (CFIndex) i < CFArrayGetCount(arr)) ? CFArrayGetValueAtIndex(arr, (CFIndex) i) : NULL;
			if (ctx->createFlags & kFSEventStreamCreateFlagUseExtendedData)
			{
				if (elem && CFGetTypeID(elem) == CFDictionaryGetTypeID())
				{
					ctx->sawCFDict++;
					CFStringRef p = (CFStringRef) CFDictionaryGetValue((CFDictionaryRef) elem, kFSEventStreamEventExtendedDataPathKey);
					if (p && CFGetTypeID(p) == CFStringGetTypeID())
						CFStringGetCString(p, pathBuf, sizeof(pathBuf), kCFStringEncodingUTF8);
				}
			}
			else if (elem && CFGetTypeID(elem) == CFStringGetTypeID())
			{
				ctx->sawCFString++;
				CFStringGetCString((CFStringRef) elem, pathBuf, sizeof(pathBuf), kCFStringEncodingUTF8);
			}
		}
		else
		{
			const char* s = ((char**) eventPaths)[i];
			if (s)
				snprintf(pathBuf, sizeof(pathBuf), "%s", s);
		}

		if (flags[i] & kFSEventStreamEventFlagMustScanSubDirs)
		{
			ctx->mustScanCount++;
			if (ctx->historyDoneCount == 0)
				ctx->mustScanBeforeHistoryDone++;
			if (ctx->secondExpectedPath && strcmp(pathBuf, ctx->secondExpectedPath) == 0)
				ctx->sawSecondRootScan++;
		}
		if (flags[i] & kFSEventStreamEventFlagHistoryDone)
		{
			ctx->historyDoneCount++;
			if (flags[i] == kFSEventStreamEventFlagHistoryDone)
				ctx->historyDoneExactFlags++;
			ctx->historyDoneId = ids[i];
			ctx->latestInHistoryDoneCb = latest;
			if (ctx->expectedPath && strcmp(pathBuf, ctx->expectedPath) == 0)
				ctx->sawPathMatch++;
			if (ctx->historySem)
				dispatch_semaphore_signal(ctx->historySem);
			if (ctx->stopRunLoopOnHistoryDone)
				CFRunLoopStop(CFRunLoopGetCurrent());
		}
		else if (!(flags[i] & kFSEventStreamEventFlagMustScanSubDirs))
		{
			ctx->liveEvents++;
			if (ctx->liveSem)
				dispatch_semaphore_signal(ctx->liveSem);
		}
	}
}

static int g_releaseCount;
static void ctx_release(const void* info) { (void) info; __atomic_add_fetch(&g_releaseCount, 1, __ATOMIC_SEQ_CST); }

static void finish_stream(FSEventStreamRef st)
{
	FSEventStreamStop(st); FSEventStreamInvalidate(st); FSEventStreamRelease(st);
}

static FSEventStreamRef start_rl_stream(HistCtx* ctx, CFArrayRef paths,
	FSEventStreamEventId sinceWhen, double latency, FSEventStreamCreateFlags flags,
	CFAllocatorReleaseCallBack releaseCb, double runSeconds)
{
	FSEventStreamContext sctx = { 0, ctx, NULL, releaseCb, NULL };
	FSEventStreamRef st = FSEventStreamCreate(NULL, hist_cb, &sctx, paths, sinceWhen, latency, flags);
	CHECK(st != NULL);
	if (!st)
		return NULL;
	CHECK(FSEventStreamGetLatestEventId(st) == sinceWhen);
	FSEventStreamScheduleWithRunLoop(st, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode);
	CHECK(FSEventStreamStart(st));
	if (runSeconds > 0.0)
		CFRunLoopRunInMode(kCFRunLoopDefaultMode, runSeconds, false);
	return st;
}

int main(void)
{
	signal(SIGALRM, on_alarm);
	alarm(30);

	char rootDir[PATH_MAX];
	snprintf(rootDir, sizeof(rootDir), "/tmp/fsevents-hist.XXXXXX");
	if (!mkdtemp(rootDir))
	{
		perror("mkdtemp");
		return 1;
	}

	char dirA[PATH_MAX], dirB[PATH_MAX], dirATrailing[PATH_MAX];
	snprintf(dirA, sizeof(dirA), "%s/a", rootDir);
	snprintf(dirB, sizeof(dirB), "%s/b", rootDir);
	snprintf(dirATrailing, sizeof(dirATrailing), "%s/a/", rootDir);
	CHECK(mkdir(dirA, 0755) == 0);
	CHECK(mkdir(dirB, 0755) == 0);

	CFStringRef cfA = CFStringCreateWithFileSystemRepresentation(NULL, dirA);
	CFStringRef cfATrail = CFStringCreateWithFileSystemRepresentation(NULL, dirATrailing);
	CFStringRef cfB = CFStringCreateWithFileSystemRepresentation(NULL, dirB);
	CFArrayRef pathsA = CFArrayCreate(NULL, (const void**) &cfA, 1, &kCFTypeArrayCallBacks);
	CFArrayRef pathsATrail = CFArrayCreate(NULL, (const void**) &cfATrail, 1, &kCFTypeArrayCallBacks);
	const void* twoPtrs[2] = { cfA, cfB };
	CFArrayRef pathsAB = CFArrayCreate(NULL, twoPtrs, 2, &kCFTypeArrayCallBacks);

	struct stat st;
	CHECK(stat(dirA, &st) == 0);
	CFUUIDRef devUUID = FSEventsCopyUUIDForDevice(st.st_dev);
	const bool noPersistentLog = (devUUID == NULL);
	if (devUUID)
		CFRelease(devUUID);

	// 1. sinceWhen == kFSEventStreamEventIdSinceNow: no HistoryDone, latest == SinceNow.
	{
		HistCtx ctx = { .expectedPath = dirA, .stopRunLoopOnHistoryDone = 1 };
		FSEventStreamRef st1 = start_rl_stream(&ctx, pathsA, kFSEventStreamEventIdSinceNow, 0.0, 0, NULL, 0.25);
		CHECK(ctx.callbacks == 0 && ctx.historyDoneCount == 0);
		CHECK(FSEventStreamGetLatestEventId(st1) == kFSEventStreamEventIdSinceNow);
		finish_stream(st1);
	}

	// 2. sinceWhen == FSEventsGetCurrentEventId() with trailing slash and 30s latency:
	//    HistoryDone fires immediately, strips trailing slash, updates latestEventId
	//    before callback, emits no MustScanSubDirs, and does not re-fire on restart.
	{
		FSEventStreamEventId cur = FSEventsGetCurrentEventId();
		HistCtx ctx = { .expectedPath = dirA, .stopRunLoopOnHistoryDone = 1 };
		FSEventStreamRef st2 = start_rl_stream(&ctx, pathsATrail, cur, 30.0, 0, NULL, 2.0);
		CHECK(ctx.historyDoneCount == 1 && ctx.historyDoneExactFlags == 1 && ctx.mustScanCount == 0);
		CHECK(ctx.sawPathMatch == 1 && ctx.historyDoneId >= cur);
		CHECK(ctx.latestInHistoryDoneCb == ctx.historyDoneId);
		CHECK(FSEventStreamGetLatestEventId(st2) == ctx.historyDoneId);
		FSEventStreamStop(st2);
		CHECK(FSEventStreamStart(st2));
		CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.25, false);
		CHECK(ctx.historyDoneCount == 1);
		finish_stream(st2);
	}

	// 3. UseCFTypes (CFStringRef) and UseCFTypes | UseExtendedData (CFDictionaryRef).
	{
		FSEventStreamEventId cur = FSEventsGetCurrentEventId();
		HistCtx ctxStr = { .expectedPath = dirA, .stopRunLoopOnHistoryDone = 1, .createFlags = kFSEventStreamCreateFlagUseCFTypes };
		FSEventStreamRef stStr = start_rl_stream(&ctxStr, pathsA, cur, 0.0, ctxStr.createFlags, NULL, 2.0);
		CHECK(ctxStr.historyDoneCount == 1 && ctxStr.sawCFString == 1 && ctxStr.sawPathMatch == 1);
		finish_stream(stStr);

		HistCtx ctxDict = { .expectedPath = dirA, .stopRunLoopOnHistoryDone = 1,
			.createFlags = kFSEventStreamCreateFlagUseCFTypes | kFSEventStreamCreateFlagUseExtendedData };
		FSEventStreamRef stDict = start_rl_stream(&ctxDict, pathsA, cur, 0.0, ctxDict.createFlags, NULL, 2.0);
		CHECK(ctxDict.historyDoneCount == 1 && ctxDict.sawCFDict == 1 && ctxDict.sawPathMatch == 1);
		finish_stream(stDict);
	}

	// 4. Stale/mismatched sinceWhen without a persistent log: 0 (two roots), 1, and futureId.
	if (noPersistentLog)
	{
		CHECK(FSEventsGetCurrentEventId() > 1);

		HistCtx ctx0 = { .expectedPath = dirA, .secondExpectedPath = dirB, .stopRunLoopOnHistoryDone = 1 };
		FSEventStreamRef st0 = start_rl_stream(&ctx0, pathsAB, 0, 0.0, 0, NULL, 2.0);
		CHECK(ctx0.mustScanCount == 2 && ctx0.mustScanBeforeHistoryDone == 2 && ctx0.sawSecondRootScan == 1);
		CHECK(ctx0.historyDoneCount == 1 && ctx0.historyDoneExactFlags == 1 && ctx0.sawPathMatch == 1);
		CHECK(ctx0.historyDoneId != 0 && ctx0.latestInHistoryDoneCb == ctx0.historyDoneId);
		CHECK(FSEventStreamGetLatestEventId(st0) == ctx0.historyDoneId);
		finish_stream(st0);

		HistCtx ctx1 = { .expectedPath = dirA, .stopRunLoopOnHistoryDone = 1 };
		FSEventStreamRef st1b = start_rl_stream(&ctx1, pathsA, 1, 0.0, 0, NULL, 2.0);
		CHECK(ctx1.mustScanCount == 1 && ctx1.mustScanBeforeHistoryDone == 1);
		CHECK(ctx1.historyDoneCount == 1 && ctx1.historyDoneExactFlags == 1 && ctx1.historyDoneId > 1);
		CHECK(ctx1.latestInHistoryDoneCb == ctx1.historyDoneId && FSEventStreamGetLatestEventId(st1b) == ctx1.historyDoneId);
		finish_stream(st1b);

		FSEventStreamEventId futureId = FSEventsGetCurrentEventId() + 100000;
		HistCtx ctxFut = { .expectedPath = dirA, .stopRunLoopOnHistoryDone = 1 };
		FSEventStreamRef stFut = start_rl_stream(&ctxFut, pathsA, futureId, 0.0, 0, NULL, 2.0);
		CHECK(ctxFut.mustScanCount == 1 && ctxFut.mustScanBeforeHistoryDone == 1);
		CHECK(ctxFut.historyDoneCount == 1 && ctxFut.historyDoneExactFlags == 1);
		CHECK(ctxFut.historyDoneId == FSEventsGetCurrentEventId() && ctxFut.latestInHistoryDoneCb == ctxFut.historyDoneId);
		finish_stream(stFut);
	}

	// 5. Dispatch queue + Stop/Start restart + live event after restart.
	{
		FSEventStreamEventId cur = FSEventsGetCurrentEventId();
		dispatch_semaphore_t histSem = dispatch_semaphore_create(0);
		dispatch_semaphore_t liveSem = dispatch_semaphore_create(0);
		dispatch_queue_t q = dispatch_queue_create("org.darlinghq.test.fsevents.hist", DISPATCH_QUEUE_SERIAL);
		HistCtx ctx = {
			.expectedPath = dirA,
			.createFlags = kFSEventStreamCreateFlagFileEvents,
			.historySem = histSem,
			.liveSem = liveSem
		};
		FSEventStreamContext sctx = { 0, &ctx, NULL, NULL, NULL };
		FSEventStreamRef st5 = FSEventStreamCreate(NULL, hist_cb, &sctx, pathsA,
			cur, 0.0, ctx.createFlags);
		FSEventStreamSetDispatchQueue(st5, q);
		CHECK(FSEventStreamStart(st5));
		CHECK(dispatch_semaphore_wait(histSem, dispatch_time(DISPATCH_TIME_NOW, 2 * NSEC_PER_SEC)) == 0);
		dispatch_sync(q, ^{});
		CHECK(ctx.historyDoneCount == 1);
		CHECK(ctx.historyDoneExactFlags == 1);
		CHECK(ctx.sawPathMatch == 1);
		FSEventStreamEventId afterHist = FSEventStreamGetLatestEventId(st5);
		CHECK(afterHist >= cur);

		FSEventStreamStop(st5);
		CHECK(FSEventStreamStart(st5));
		CHECK(dispatch_semaphore_wait(histSem, dispatch_time(DISPATCH_TIME_NOW, 300 * NSEC_PER_MSEC)) != 0);
		dispatch_sync(q, ^{});
		CHECK(ctx.historyDoneCount == 1);

		char filePath[PATH_MAX];
		snprintf(filePath, sizeof(filePath), "%s/live.txt", dirA);
		int fd = open(filePath, O_WRONLY | O_CREAT, 0644);
		CHECK(fd >= 0);
		if (fd >= 0)
			close(fd);
		CHECK(dispatch_semaphore_wait(liveSem, dispatch_time(DISPATCH_TIME_NOW, 2 * NSEC_PER_SEC)) == 0);
		FSEventStreamStop(st5);
		FSEventStreamInvalidate(st5);
		dispatch_sync(q, ^{});
		CHECK(ctx.liveEvents >= 1);
		CHECK(ctx.historyDoneCount == 1);
		CHECK(FSEventStreamGetLatestEventId(st5) > afterHist);

		FSEventStreamRelease(st5);
		dispatch_release(q);
		dispatch_release(histSem);
		dispatch_release(liveSem);
	}

	// 6. Start -> Stop -> Invalidate -> Release without running run loop:
	//    no callback, latestEventId stays at sinceWhen, and context is released.
	{
		HistCtx ctx = { .expectedPath = dirA };
		FSEventStreamRef st6 = start_rl_stream(&ctx, pathsA, 0, 0.0, 0, ctx_release, 0.0);
		FSEventStreamStop(st6);
		FSEventStreamInvalidate(st6);
		CHECK(FSEventStreamGetLatestEventId(st6) == 0);
		FSEventStreamRelease(st6);
		CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.1, false);
		CHECK(ctx.callbacks == 0 && __atomic_load_n(&g_releaseCount, __ATOMIC_SEQ_CST) == 1);
	}

	// 7. FSEventStreamCreateRelativeToDevice delivers HistoryDone with relative path
	//    (and an unmounted device reports nothing without crashing).
	{
		char mount[PATH_MAX] = "";
		if (mount_points_of(st.st_dev, mount, sizeof(mount)) > 0)
		{
			const char* rel = dirA;
			if (strcmp(mount, "/") != 0 && strncmp(dirA, mount, strlen(mount)) == 0)
				rel = dirA + strlen(mount);
			while (*rel == '/')
				rel++;

			CFStringRef cfRel = CFStringCreateWithCString(NULL, rel, kCFStringEncodingUTF8);
			CFArrayRef relPaths = CFArrayCreate(NULL, (const void**) &cfRel, 1, &kCFTypeArrayCallBacks);
			FSEventStreamEventId cur = FSEventsGetCurrentEventId();
			HistCtx ctx = { .expectedPath = rel, .stopRunLoopOnHistoryDone = 1 };
			FSEventStreamContext sctx = { 0, &ctx, NULL, NULL, NULL };
			FSEventStreamRef stDev = FSEventStreamCreateRelativeToDevice(NULL, hist_cb, &sctx,
				st.st_dev, relPaths, cur, 0.0, 0);
			CHECK(stDev != NULL);
			CHECK(FSEventStreamGetLatestEventId(stDev) == cur);
			FSEventStreamScheduleWithRunLoop(stDev, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode);
			CHECK(FSEventStreamStart(stDev));
			CFRunLoopRunInMode(kCFRunLoopDefaultMode, 2.0, false);
			CHECK(ctx.historyDoneCount == 1);
			CHECK(ctx.historyDoneExactFlags == 1);
			CHECK(ctx.sawPathMatch == 1);
			finish_stream(stDev);
			CFRelease(relPaths);
			CFRelease(cfRel);
		}

		// Unmounted device reports nothing.
		const dev_t unmounted = (dev_t) 0x7fff1234;
		CFStringRef slash = CFSTR("/");
		CFArrayRef slashPaths = CFArrayCreate(NULL, (const void**) &slash, 1, &kCFTypeArrayCallBacks);
		FSEventStreamEventId cur = FSEventsGetCurrentEventId();
		HistCtx ctxU = { .expectedPath = "", .stopRunLoopOnHistoryDone = 1 };
		FSEventStreamContext sctxU = { 0, &ctxU, NULL, NULL, NULL };
		FSEventStreamRef stU = FSEventStreamCreateRelativeToDevice(NULL, hist_cb, &sctxU,
			unmounted, slashPaths, cur, 0.0, 0);
		CHECK(stU != NULL);
		FSEventStreamScheduleWithRunLoop(stU, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode);
		CHECK(FSEventStreamStart(stU));
		CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.2, false);
		CHECK(ctxU.callbacks == 0);
		CHECK(ctxU.historyDoneCount == 0);
		finish_stream(stU);
		CFRelease(slashPaths);
	}

	CFRelease(pathsA);
	CFRelease(pathsATrail);
	CFRelease(pathsAB);
	CFRelease(cfA);
	CFRelease(cfATrail);
	CFRelease(cfB);
	nftw(rootDir, remove_entry, 16, FTW_DEPTH | FTW_PHYS);

	if (g_failures == 0)
		printf("PASS: fsevents-history-done\n");
	else
		printf("FAIL: fsevents-history-done (%d failure(s))\n", g_failures);
	return g_failures != 0;
}
