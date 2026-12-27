// CFLAGS: -fblocks -framework CoreMedia -framework CoreFoundation -framework Foundation -lobjc
/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

// Changing the source of a timebase: its time and rate stay, its derived timebases follow the new source, cycles and
// bad arguments are refused, and the two source-change notifications are posted to both notification centers, as is
// the effective rate notification when a source or rate change alters that rate.
// https://developer.apple.com/documentation/coremedia/cmtimebase
// The error codes chosen for bad arguments are not documented. Prints PASS when everything holds; the exit code is the
// number of failed checks.

#include <CoreMedia/CoreMedia.h>
#include <math.h>
#include <objc/message.h>
#include <stdio.h>

static int failures;

#define CHECK(cond) do { if (!(cond)) { failures++; printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)
#define NEAR(time, expected, tolerance) (CMTIME_IS_NUMERIC(time) && fabs(CMTimeGetSeconds(time) - (expected)) <= (tolerance))

static int sourceChanges, masterChanges, fires;
// Seen by the NSNotificationCenter observers.
static int nsSourceChanges, nsMasterChanges, rateChanges;

static void changed(CFNotificationCenterRef center, void *observer, CFStringRef name, const void *object, CFDictionaryRef info)
{
	if (name == kCMTimebaseNotification_SourceDidChange)
		sourceChanges++;
	else
		masterChanges++;
}

static void run(double duration) { CFRunLoopRunInMode(kCFRunLoopDefaultMode, duration, false); }

static void observeNS(CFStringRef name, CMTimebaseRef timebase, int *count)
{
	id center = ((id (*)(id, SEL))objc_msgSend)((id)objc_getClass("NSNotificationCenter"), sel_registerName("defaultCenter"));
	((id (*)(id, SEL, CFStringRef, const void *, void *, void (^)(void *)))objc_msgSend)(center,
		sel_registerName("addObserverForName:object:queue:usingBlock:"), name, timebase, NULL, ^(void *notification) { (*count)++; });
}

static CMTimebaseRef newTimebase(CMTimebaseRef source)
{
	CMTimebaseRef timebase = NULL;
	if (source != NULL)
		CHECK(CMTimebaseCreateWithSourceTimebase(NULL, source, &timebase) == noErr);
	else
		CHECK(CMTimebaseCreateWithSourceClock(NULL, CMClockGetHostTimeClock(), &timebase) == noErr);
	return timebase;
}

int main(void)
{
	CMClockRef host = CMClockGetHostTimeClock();
	// The parent is stopped and reads 100 s; the other one runs at rate 3.
	CMTimebaseRef parent = newTimebase(NULL), fast = newTimebase(NULL);
	CHECK(CMTimebaseSetTime(parent, CMTimeMake(100, 1)) == noErr);
	CHECK(CMTimebaseSetRate(fast, 3.0) == noErr);

	CMTimebaseRef timebase = newTimebase(parent), child = newTimebase(timebase);
	CHECK(CMTimebaseSetTime(timebase, CMTimeMake(10, 1)) == noErr);
	CHECK(CMTimebaseSetRate(timebase, 2.0) == noErr);
	CHECK(CMTimebaseSetTime(child, CMTimeMake(1000, 1)) == noErr);
	CHECK(CMTimebaseSetRate(child, 1.0) == noErr);

	CFNotificationCenterRef center = CFNotificationCenterGetLocalCenter();
	CFNotificationCenterAddObserver(center, &sourceChanges, changed, kCMTimebaseNotification_SourceDidChange, timebase,
		CFNotificationSuspensionBehaviorDeliverImmediately);
	CFNotificationCenterAddObserver(center, &masterChanges, changed, kCMTimebaseNotification_MasterDidChange, timebase,
		CFNotificationSuspensionBehaviorDeliverImmediately);

	observeNS(kCMTimebaseNotification_SourceDidChange, timebase, &nsSourceChanges);
	observeNS(kCMTimebaseNotification_MasterDidChange, timebase, &nsMasterChanges);
	observeNS(kCMTimebaseNotification_EffectiveRateChanged, timebase, &rateChanges);

	// A timer of the child: 0.3 s of the child ahead, which is never reached under a stopped source.
	CFRunLoopTimerRef timer = CFRunLoopTimerCreateWithHandler(NULL, kCMTimebaseFarFutureCFAbsoluteTime,
		kCMTimebaseVeryLongCFTimeInterval, 0, 0, ^(CFRunLoopTimerRef t) { fires++; });
	CHECK(CMTimebaseAddTimer(child, timer, CFRunLoopGetCurrent()) == noErr);
	CFRunLoopAddTimer(CFRunLoopGetCurrent(), timer, kCFRunLoopDefaultMode);
	CHECK(CMTimebaseSetTimerNextFireTime(child, timer, CMTimeMake(10003, 10), 0) == noErr);

	// Under a stopped source nothing moves.
	run(0.2);
	CHECK(fires == 0);
	CHECK(NEAR(CMTimebaseGetTime(timebase), 10.0, 1e-6));

	// To the host clock: the same time and rate, and now it moves, at rate 2; the child follows.
	CHECK(CMTimebaseSetSourceClock(timebase, host) == noErr);
	CHECK(sourceChanges == 1 && masterChanges == 1);
	CHECK(nsSourceChanges == 1 && nsMasterChanges == 1);
	// From effective rate 0 under the stopped source to 2.
	CHECK(rateChanges == 1);
	CHECK(CMTimebaseGetRate(timebase) == 2.0 && CMTimebaseGetEffectiveRate(timebase) == 2.0);
	CHECK(NEAR(CMTimebaseGetTime(timebase), 10.0, 0.05));
	CHECK(NEAR(CMTimebaseGetTime(child), 1000.0, 0.05));
	CMClockOrTimebaseRef source = CMTimebaseCopySource(timebase);
	CHECK(source == host);
	CFRelease(source);
	CHECK(CMTimebaseGetMasterTimebase(timebase) == NULL);
	// The child's timer follows: 1000.3 is now 0.15 s away.
	run(0.4);
	CHECK(fires == 1);
	CHECK(NEAR(CMTimebaseGetTime(timebase), 10.8, 0.2));
	CHECK(NEAR(CMTimebaseGetTime(child), 1000.8, 0.2));

	// The same source again changes and posts nothing.
	CHECK(CMTimebaseSetSourceClock(timebase, host) == noErr);
	CHECK(sourceChanges == 1 && masterChanges == 1);

	// To a timebase running at rate 3: no jump, effective rate 6.
	CMTime before = CMTimebaseGetTime(timebase);
	CHECK(CMTimebaseSetSourceTimebase(timebase, fast) == noErr);
	CHECK(sourceChanges == 2 && masterChanges == 2);
	CHECK(nsSourceChanges == 2 && nsMasterChanges == 2 && rateChanges == 2);
	CHECK(NEAR(CMTimebaseGetTime(timebase), CMTimeGetSeconds(before), 0.05));
	CHECK(CMTimebaseGetRate(timebase) == 2.0 && CMTimebaseGetEffectiveRate(timebase) == 6.0);
	CHECK(CMTimebaseGetEffectiveRate(child) == 6.0);
	CHECK(CMTimebaseGetMasterTimebase(timebase) == fast);
	CHECK(CMTimebaseGetUltimateMasterClock(child) == host);

	// A rate change is announced once; the same rate again and setting the time are not.
	CHECK(CMTimebaseSetRate(timebase, 1.0) == noErr && rateChanges == 3);
	CHECK(CMTimebaseSetRate(timebase, 1.0) == noErr && rateChanges == 3);
	CHECK(CMTimebaseSetTime(timebase, before) == noErr && rateChanges == 3);
	CHECK(CMTimebaseSetRateAndAnchorTime(timebase, 2.0, before, CMSyncGetTime(fast)) == noErr && rateChanges == 4);
	before = CMTimebaseGetTime(timebase);

	// The old source is no longer observed.
	CHECK(CMTimebaseSetTime(parent, CMTimeMake(500, 1)) == noErr);
	CHECK(NEAR(CMTimebaseGetTime(timebase), CMTimeGetSeconds(before), 0.1));

	// Cycles and bad arguments change nothing.
	CHECK(CMTimebaseSetSourceTimebase(timebase, timebase) == kCMTimebaseError_InvalidParameter);
	CHECK(CMTimebaseSetSourceTimebase(timebase, child) == kCMTimebaseError_InvalidParameter);
	CHECK(CMTimebaseSetSourceTimebase(fast, child) == kCMTimebaseError_InvalidParameter);
	CHECK(CMTimebaseSetSourceTimebase(NULL, fast) == kCMTimebaseError_MissingRequiredParameter);
	CHECK(CMTimebaseSetSourceTimebase(timebase, NULL) == kCMTimebaseError_MissingRequiredParameter);
	CHECK(CMTimebaseSetSourceClock(timebase, NULL) == kCMTimebaseError_MissingRequiredParameter);
	CHECK(CMTimebaseSetSourceClock(timebase, (CMClockRef)fast) == kCMTimebaseError_InvalidParameter);
	CHECK(CMTimebaseSetSourceTimebase(timebase, (CMTimebaseRef)host) == kCMTimebaseError_InvalidParameter);
	CHECK(sourceChanges == 2 && masterChanges == 2);
	CHECK(CMTimebaseGetMasterTimebase(timebase) == fast);

	// The older names do the same; a released former source does not matter.
	CHECK(CMTimebaseSetMasterClock(timebase, host) == noErr);
	CFRelease(fast);
	CHECK(CMTimebaseSetMasterTimebase(timebase, parent) == noErr);
	CHECK(CMTimebaseGetEffectiveRate(timebase) == 0.0);
	CHECK(sourceChanges == 4 && masterChanges == 4);

	CFNotificationCenterRemoveEveryObserver(center, &sourceChanges);
	CFNotificationCenterRemoveEveryObserver(center, &masterChanges);
	// The timebase keeps its source alive.
	CFRelease(parent);
	CHECK(NEAR(CMTimebaseGetTime(timebase), CMTimeGetSeconds(before), 0.2));
	CHECK(CMTimebaseRemoveTimer(child, timer) == noErr);
	CFRunLoopTimerInvalidate(timer);
	CFRelease(timer);
	CFRelease(child);
	CFRelease(timebase);

	if (!failures)
		printf("PASS\n");
	return failures;
}
