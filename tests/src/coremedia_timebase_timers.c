// CFLAGS: -fblocks -framework CoreMedia -framework CoreFoundation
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

// Timers that a timebase manages: run loop timers and timer dispatch sources, which behave alike.
// https://developer.apple.com/documentation/coremedia/cmtimebase
// The expected values are what macOS 26.7.3 (x86_64) does with the same calls. How late a timer fires depends on the
// machine, so a timer may be late by LATE seconds, but never early. Prints PASS when everything holds; the exit code
// is the number of failed checks.

#include <CoreMedia/CoreMedia.h>
#include <math.h>
#include <stdio.h>
#include <unistd.h>

#define LATE 0.4
#define MAX_FIRES 4

static int failures;
static const char *kind;

#define CHECK(cond) do { if (!(cond)) { failures++; printf("FAIL line %d (%s): %s\n", __LINE__, kind, #cond); } } while (0)

static CMTimebaseRef timebase;
static CFRunLoopTimerRef timer;
static dispatch_source_t source;
static CFAbsoluteTime start;
static int fires;
static double firedAt[MAX_FIRES];

static CMTime seconds(double value) { return CMTimeMakeWithSeconds(value, 1000); }
static void run(double duration) { CFRunLoopRunInMode(kCFRunLoopDefaultMode, duration, false); }

static void fired(void)
{
	if (fires < MAX_FIRES)
		firedAt[fires] = CFAbsoluteTimeGetCurrent() - start;
	fires++;
}

static CFRunLoopTimerRef newTimer(CFTimeInterval interval)
{
	return CFRunLoopTimerCreateWithHandler(NULL, kCMTimebaseFarFutureCFAbsoluteTime, interval, 0, 0, ^(CFRunLoopTimerRef t) { fired(); });
}

static OSStatus add(void)
{
	return source != NULL ? CMTimebaseAddTimerDispatchSource(timebase, source) : CMTimebaseAddTimer(timebase, timer, CFRunLoopGetMain());
}

static OSStatus takeAway(void)
{
	return source != NULL ? CMTimebaseRemoveTimerDispatchSource(timebase, source) : CMTimebaseRemoveTimer(timebase, timer);
}

static OSStatus fireAt(CMTime time)
{
	return source != NULL ? CMTimebaseSetTimerDispatchSourceNextFireTime(timebase, source, time, 0)
		: CMTimebaseSetTimerNextFireTime(timebase, timer, time, 0);
}

static OSStatus fireNow(void)
{
	return source != NULL ? CMTimebaseSetTimerDispatchSourceToFireImmediately(timebase, source)
		: CMTimebaseSetTimerToFireImmediately(timebase, timer);
}

// Starts a case: a new timebase at time 0, with a new timer that is attached to the run loop but not yet added.
static void begin(Boolean dispatch, Float64 rate)
{
	CMTimebaseCreateWithMasterClock(NULL, CMClockGetHostTimeClock(), &timebase);
	if (dispatch) {
		source = dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER, 0, 0, dispatch_get_main_queue());
		dispatch_source_set_event_handler(source, ^{ fired(); });
		dispatch_resume(source);
	} else {
		timer = newTimer(kCMTimebaseVeryLongCFTimeInterval);
		CFRunLoopAddTimer(CFRunLoopGetMain(), timer, kCFRunLoopCommonModes);
	}
	fires = 0;
	start = CFAbsoluteTimeGetCurrent();
	CHECK(CMTimebaseSetRate(timebase, rate) == noErr);
}

static void end(void)
{
	if (source != NULL) {
		dispatch_source_cancel(source);
		dispatch_release(source);
		source = NULL;
	} else {
		CFRunLoopTimerInvalidate(timer);
		CFRelease(timer);
		timer = NULL;
	}
	CFRelease(timebase);
}

// Whether the fire number `index` came at `expected` seconds after the start of the case, or a little later.
static Boolean onTime(int index, double expected)
{
	Boolean good = fires > index && firedAt[index] >= expected - 0.02 && firedAt[index] <= expected + LATE;
	if (!good)
		printf("(%s) fires: %d, number %d at %.3f, expected %.3f\n", kind, fires, index, fires > index ? firedAt[index] : NAN, expected);
	return good;
}

static void testFireTimes(Boolean dispatch)
{
	begin(dispatch, 1);
	CHECK(add() == noErr);
	CHECK(fireAt(seconds(0.3)) == noErr);
	run(0.9);
	CHECK(fires == 1 && onTime(0, 0.3));
	// A rate change does not fire it again; setting the time back does, because the fire time is kept.
	CMTimebaseSetRate(timebase, 2);
	run(0.2);
	CHECK(fires == 1);
	double back = CFAbsoluteTimeGetCurrent() - start;
	CMTimebaseSetTime(timebase, kCMTimeZero);
	run(0.7);
	CHECK(fires == 2 && onTime(1, back + 0.15));
	end();

	// A stopped timebase does not fire timers, not even for a time that has passed. The time that is set
	// last fires once the timebase runs and gets there.
	begin(dispatch, 0);
	add();
	CHECK(fireAt(seconds(-1)) == noErr);
	run(0.2);
	CHECK(fires == 0);
	CHECK(fireAt(seconds(0.3)) == noErr);
	run(0.2);
	double started = CFAbsoluteTimeGetCurrent() - start;
	CMTimebaseSetRate(timebase, 1);
	run(0.9);
	CHECK(fires == 1 && onTime(0, started + 0.3));
	end();

	// Rate changes move the fire date, or take it away.
	begin(dispatch, 1);
	add();
	fireAt(seconds(5));
	CMTimebaseSetRate(timebase, 20);
	run(0.8);
	CHECK(fires == 1 && onTime(0, 0.25));
	end();
	begin(dispatch, 1);
	add();
	fireAt(seconds(1));
	CMTimebaseSetRate(timebase, 0);
	run(1.4);
	CHECK(fires == 0);
	end();

	// A time set in the past fires at once, but a jump past the fire time does not fire.
	begin(dispatch, 1);
	add();
	fireAt(seconds(-1));
	run(0.4);
	CHECK(fires == 1 && onTime(0, 0));
	end();
	begin(dispatch, 1);
	add();
	fireAt(seconds(1));
	CMTimebaseSetTime(timebase, seconds(2));
	run(1.4);
	CHECK(fires == 0);
	end();

	// Backwards: a lower time is ahead, a higher one has passed.
	begin(dispatch, -1);
	add();
	fireAt(seconds(-0.3));
	run(0.8);
	CHECK(fires == 1 && onTime(0, 0.3));
	double set = CFAbsoluteTimeGetCurrent() - start;
	fireAt(seconds(1));
	run(0.4);
	CHECK(fires == 2 && onTime(1, set));
	end();
}

// Changes at the moment a timer is due.
static void testDue(Boolean dispatch)
{
	// A timebase that starts at the fire time, or is set to it, fires.
	begin(dispatch, 0);
	add();
	fireAt(kCMTimeZero);
	CMTimebaseSetRate(timebase, 1);
	run(0.4);
	CHECK(fires == 1 && onTime(0, 0));
	double set = CFAbsoluteTimeGetCurrent() - start;
	fireAt(seconds(100));
	CMTimebaseSetTime(timebase, seconds(100));
	run(0.4);
	CHECK(fires == 2 && onTime(1, set));
	end();

	// The timer is due, but the run loop or queue has not got to it yet: a new rate leaves it due, a stop or a jump
	// does not.
	for (int change = 0; change < 3; change++) {
		begin(dispatch, 1);
		add();
		fireAt(seconds(0.1));
		usleep(200 * 1000);
		CHECK((change == 2 ? CMTimebaseSetTime(timebase, seconds(5)) : CMTimebaseSetRate(timebase, change == 0 ? 2 : 0)) == noErr);
		run(0.4);
		CHECK(fires == (change == 0 ? 1 : 0));
		end();
	}

	// It passes the fire time again on the way back.
	begin(dispatch, 1);
	add();
	fireAt(seconds(0.1));
	run(0.6);
	CHECK(fires == 1);
	double reversed = CFAbsoluteTimeGetCurrent() - start;
	CMTimebaseSetRate(timebase, -1);
	run(1.6);
	CHECK(fires == 2 && onTime(1, 2 * reversed - 0.1));
	end();
}

static void testSetting(Boolean dispatch)
{
	// Immediately: once, also when stopped, and in place of an earlier fire time.
	begin(dispatch, 0);
	add();
	CHECK(fireNow() == noErr);
	run(0.4);
	CHECK(fires == 1 && onTime(0, 0));
	end();
	begin(dispatch, 1);
	add();
	fireAt(seconds(0.3));
	CHECK(fireNow() == noErr);
	run(0.8);
	CHECK(fires == 1);
	end();

	// The last fire time counts; one that is not numeric is accepted and never comes.
	begin(dispatch, 1);
	add();
	fireAt(seconds(0.1));
	fireAt(seconds(0.3));
	run(0.8);
	CHECK(fires == 1 && onTime(0, 0.3));
	end();
	const CMTime never[] = { kCMTimeInvalid, kCMTimePositiveInfinity, kCMTimeNegativeInfinity };
	for (int i = 0; i < 3; i++) {
		begin(dispatch, 1);
		add();
		fireAt(seconds(0.1));
		CHECK(fireAt(never[i]) == noErr);
		run(0.4);
		CHECK(fires == 0);
		end();
	}
}

static void testAdding(Boolean dispatch)
{
	begin(dispatch, 1);
	CHECK(fireAt(seconds(0.1)) == kCMTimebaseError_InvalidParameter);
	CHECK(fireNow() == kCMTimebaseError_InvalidParameter);
	CHECK(takeAway() == kCMTimebaseError_InvalidParameter);
	// Adding it twice succeeds, and one removal is enough.
	CHECK(add() == noErr);
	CHECK(add() == noErr);
	CHECK(fireAt(seconds(0.1)) == noErr);
	CHECK(takeAway() == noErr);
	CHECK(takeAway() == kCMTimebaseError_InvalidParameter);
	CHECK(fireAt(seconds(0.1)) == kCMTimebaseError_InvalidParameter);
	run(0.4);
	CHECK(fires == 0);

	CMTimebaseRef saved = timebase;
	timebase = NULL;
	CHECK(add() == kCMTimebaseError_MissingRequiredParameter);
	CHECK(fireAt(kCMTimeZero) == kCMTimebaseError_MissingRequiredParameter);
	CHECK(fireNow() == kCMTimebaseError_MissingRequiredParameter);
	CHECK(takeAway() == kCMTimebaseError_MissingRequiredParameter);
	timebase = saved;
	end();
}

static void testLifetime(Boolean dispatch)
{
	// A cancelled timer counts as removed.
	begin(dispatch, 1);
	add();
	if (dispatch)
		dispatch_source_cancel(source);
	else
		CFRunLoopTimerInvalidate(timer);
	CHECK(fireAt(seconds(0.1)) == kCMTimebaseError_InvalidParameter);
	CHECK(CMTimebaseSetRate(timebase, 2) == noErr);
	CHECK(takeAway() == kCMTimebaseError_InvalidParameter);
	end();

	// A timer keeps its fire date when its timebase goes away.
	begin(dispatch, 1);
	add();
	fireAt(seconds(0.2));
	CFRelease(timebase);
	run(0.7);
	CHECK(fires == 1 && onTime(0, 0.2));
	CMTimebaseCreateWithMasterClock(NULL, CMClockGetHostTimeClock(), &timebase);
	end();
}

// A change of a master moves the timers of the timebases that follow it.
static void testMaster(Boolean dispatch)
{
	begin(dispatch, 1);
	CMTimebaseRef master = NULL, child = timebase;
	CMTimebaseCreateWithMasterClock(NULL, CMClockGetHostTimeClock(), &master);
	CMTimebaseCreateWithMasterTimebase(NULL, master, &timebase);
	CMTimebaseRef sibling = NULL;
	CMTimebaseCreateWithMasterTimebase(NULL, master, &sibling);
	CMTimebaseSetRate(timebase, 1);
	add();
	fireAt(seconds(0.3));
	run(0.5);
	CHECK(fires == 0);
	double started = CFAbsoluteTimeGetCurrent() - start;
	CMTimebaseSetRate(master, 2);
	run(0.7);
	CHECK(fires == 1 && onTime(0, started + 0.15));
	// The master outlives its children, whichever goes first, and can still change.
	CFRelease(timebase);
	CHECK(CMTimebaseSetRate(master, 3) == noErr);
	CFRelease(sibling);
	timebase = child;
	CHECK(CMTimebaseSetRate(master, 1) == noErr);
	CFRelease(master);
	end();
}

static void testArguments(void)
{
	CFRunLoopRef loop = CFRunLoopGetMain();
	begin(false, 1);
	CHECK(CMTimebaseAddTimer(timebase, NULL, loop) == kCMTimebaseError_MissingRequiredParameter);
	CHECK(CMTimebaseAddTimer(timebase, timer, NULL) == kCMTimebaseError_MissingRequiredParameter);
	CHECK(CMTimebaseRemoveTimer(timebase, NULL) == kCMTimebaseError_MissingRequiredParameter);
	CHECK(CMTimebaseSetTimerNextFireTime(timebase, NULL, kCMTimeZero, 0) == kCMTimebaseError_MissingRequiredParameter);
	CHECK(CMTimebaseAddTimerDispatchSource(timebase, NULL) == kCMTimebaseError_MissingRequiredParameter);
	CHECK(CMTimebaseRemoveTimerDispatchSource(timebase, NULL) == kCMTimebaseError_MissingRequiredParameter);
	CHECK(CMTimebaseSetTimerDispatchSourceNextFireTime(timebase, NULL, kCMTimeZero, 0) == kCMTimebaseError_MissingRequiredParameter);
	CFRunLoopTimerRef tooShort = newTimer(86399);
	CHECK(CMTimebaseAddTimer(timebase, tooShort, loop) == kCMTimebaseError_TimerIntervalTooShort);
	CFRelease(tooShort);
	CFRunLoopTimerRef longEnough = newTimer(86400);
	CHECK(CMTimebaseAddTimer(timebase, longEnough, loop) == noErr);
	CFRelease(longEnough);
	// The timebase retains the timer until it is removed.
	CFIndex before = CFGetRetainCount(timer);
	CHECK(CMTimebaseAddTimer(timebase, timer, loop) == noErr);
	CHECK(CFGetRetainCount(timer) > before);
	CHECK(CMTimebaseRemoveTimer(timebase, timer) == noErr);
	CHECK(CFGetRetainCount(timer) == before);
	end();
}

int main(void)
{
	for (int dispatch = 0; dispatch < 2; dispatch++) {
		kind = dispatch ? "dispatch source" : "run loop timer";
		testAdding(dispatch);
		testFireTimes(dispatch);
		testDue(dispatch);
		testSetting(dispatch);
		testLifetime(dispatch);
		testMaster(dispatch);
	}
	kind = "arguments";
	testArguments();
	if (failures == 0)
		printf("PASS\n");
	return failures;
}
