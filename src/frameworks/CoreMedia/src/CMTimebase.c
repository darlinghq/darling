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

/*
 * Timebases: a timeline driven by a source (a clock or another timebase, "master" in the older names) through a rate
 * and an anchor.
 * The time of a timebase is anchorTime + (master time - anchorMasterTime) * rate.
 */

#include <CoreMedia/CoreMedia.h>
#include "CMClass.h"
#include <dlfcn.h>
#include <math.h>
#include <pthread.h>
#include <stdlib.h>

// The strings are the ones Apple's library holds, read with dlsym.
// Test: tests/src/coremedia_key_constants.m
const CFStringRef kCMTimebaseNotificationKey_EventTime = CFSTR("CMTimebaseEventTime");
const CFStringRef kCMTimebaseNotification_EffectiveRateChanged = CFSTR("CMTimebaseEffectiveRateChanged");
const CFStringRef kCMTimebaseNotification_TimeJumped = CFSTR("CMTimebaseTimeJumped");
// GUESS: the next two strings follow the pattern of the ones above; they were not read from Apple's library.
const CFStringRef kCMTimebaseNotification_SourceDidChange = CFSTR("CMTimebaseSourceDidChange");
const CFStringRef kCMTimebaseNotification_MasterDidChange = CFSTR("CMTimebaseMasterDidChange");

struct OpaqueCMTimebase {
	CFRuntimeBase base;
	pthread_mutex_t lock;
	/* Guarded by the lock. */
	CFTypeRef master; /* retained: a clock or a timebase; changed only with timersLock held too */
	Float64 rate;
	CMTime anchorTime;
	CMTime anchorMasterTime;
	/* Guarded by timersLock. The children are the timebases whose master this one is; they are not retained, but
	   each retains its master and leaves the list when it is finalized or gets another master. */
	struct managedTimer *timers;
	struct OpaqueCMTimebase *children;
	struct OpaqueCMTimebase *nextSibling;
};

/* A run loop timer or a timer dispatch source that a timebase manages; the other of the two is NULL. */
struct managedTimer {
	struct managedTimer *next;
	CFRunLoopTimerRef timer;
	dispatch_source_t source;
	/* Not numeric: no time is set, or the timer was told to fire immediately. */
	CMTime fireTime;
	/* The host time in seconds the timer is set to; INFINITY when it is not to fire. */
	Float64 due;
};

/* Guards the timers and the children of all timebases, because a change of a timebase moves the timers of its
   children, and serializes the changes of anchors, rates and masters. It is taken before the lock of a timebase, never after it, and nothing is released while it is held.
   Core Foundation takes the locks of a timer and of its run loop inside it, so the release callback of any
   timer of that run loop, which can run with those locks held, must not call the functions below or release a timebase
   while another thread uses one. */
static pthread_mutex_t timersLock = PTHREAD_MUTEX_INITIALIZER;

static void releaseTimers(struct managedTimer *timers)
{
	while (timers != NULL) {
		struct managedTimer *next = timers->next;
		if (timers->timer != NULL)
			CFRelease(timers->timer);
		if (timers->source != NULL)
			dispatch_release(timers->source);
		free(timers);
		timers = next;
	}
}

/* Takes a timebase out of the children of its master. The caller holds timersLock. */
static void unlinkChild(struct OpaqueCMTimebase *timebase)
{
	struct OpaqueCMTimebase **link = &((struct OpaqueCMTimebase *)timebase->master)->children;
	while (*link != timebase)
		link = &(*link)->nextSibling;
	*link = timebase->nextSibling;
}

static void timebaseFinalize(CFTypeRef cf)
{
	struct OpaqueCMTimebase *timebase = (struct OpaqueCMTimebase *)cf;
	if (timebase->master != NULL && CFGetTypeID(timebase->master) == CFGetTypeID(cf)) {
		pthread_mutex_lock(&timersLock);
		unlinkChild(timebase);
		pthread_mutex_unlock(&timersLock);
	}
	releaseTimers(timebase->timers);
	if (timebase->master != NULL)
		CFRelease(timebase->master);
	pthread_mutex_destroy(&timebase->lock);
}

CM_CLASS(CMTimebase_, "CMTimebase", .finalize = timebaseFinalize)

CFTypeID CMTimebaseGetTypeID(void) { return CMTimebase_GetTypeID(); }

#pragma mark - Helpers

static struct OpaqueCMTimebase *asTimebase(CFTypeRef object)
{
	return object != NULL && CFGetTypeID(object) == CMTimebase_GetTypeID() ? (struct OpaqueCMTimebase *)object : NULL;
}

static Boolean isClock(CFTypeRef object)
{
	return object != NULL && CFGetTypeID(object) == CMClockGetTypeID();
}

/* GUESS: the documentation lists no results for the timebase functions. The kCMTimebaseError_ codes are used
   by their names: a NULL argument is MissingRequiredParameter, an object of the wrong type or an argument
   that cannot be used is InvalidParameter. */
static OSStatus statusForBadTimebase(CMTimebaseRef timebase)
{
	return timebase == NULL ? kCMTimebaseError_MissingRequiredParameter : kCMTimebaseError_InvalidParameter;
}

/* The time times a factor (or divided by it). Observed on macOS 26.7.3 and 10.14.4 (tests/src/coremedia_timebase.c):
   a whole-number factor multiplies the value and keeps the timescale (3/2 s at rate 2 is 6/2); any other factor
   converts the time to nanoseconds first when its timescale is coarser (rounding halves away from zero) and
   rounds the product to a whole nanosecond the same way. The arithmetic goes through a Float64, so a value above
   2^53 loses its low bits, as it does there. A rate that is not a number gives an invalid time, an infinite one
   an infinite time. The result of the timebase functions carries no HasBeenRounded flag. */
static CMTime scaledByRate(CMTime time, Float64 factor, Boolean divide)
{
	if (!CMTIME_IS_NUMERIC(time))
		return time;
	if (!divide && factor == trunc(factor) && fabs(factor) < 2147483648.0) {
		int64_t product;
		if (!__builtin_mul_overflow(time.value, (int64_t)factor, &product)) {
			time.value = product;
			return time;
		}
	}
	if (time.timescale < 1000000000)
		time = CMTimeConvertScale(time, 1000000000, kCMTimeRoundingMethod_RoundHalfAwayFromZero);
	if (!CMTIME_IS_NUMERIC(time))
		return time;
	Float64 product = divide ? (Float64)time.value / factor : (Float64)time.value * factor;
	if (isnan(product))
		return kCMTimeInvalid;
	if (product >= 9223372036854775808.0)
		return kCMTimePositiveInfinity;
	if (product <= -9223372036854775808.0)
		return kCMTimeNegativeInfinity;
	time.value = llround(product);
	if (divide && (Float64)time.value != product)
		time.flags |= kCMTimeFlags_HasBeenRounded;
	return time;
}

/* The time of a timebase with the given anchor and rate when its master reads masterNow: the anchor time plus
   the time that has passed on the master, scaled by the rate. */
static CMTime timeAtMasterTime(CMTime anchorTime, CMTime anchorMasterTime, Float64 rate, CMTime masterNow)
{
	return CMTimeAdd(anchorTime, scaledByRate(CMTimeSubtract(masterNow, anchorMasterTime), rate, false));
}

struct timebaseState {
	CFTypeRef master;
	Float64 rate;
	CMTime anchorTime;
	CMTime anchorMasterTime;
};

/* The master is retained, because another thread can change it; release the state with releaseState. With
   timersLock held that release is never the last one, as masters change only under it. */
static struct timebaseState stateOf(struct OpaqueCMTimebase *timebase)
{
	pthread_mutex_lock(&timebase->lock);
	struct timebaseState state = { CFRetain(timebase->master), timebase->rate, timebase->anchorTime, timebase->anchorMasterTime };
	pthread_mutex_unlock(&timebase->lock);
	return state;
}

static void releaseState(struct timebaseState *state)
{
	CFRelease(state->master);
}

#define SCOPED_STATE(name, timebase) struct timebaseState name __attribute__((cleanup(releaseState))) = stateOf(timebase)

/* The time of the timebase in a state. At rate zero the time is fixed: it does not change with the master's
   time, so the master is not asked. */
static CMTime timeInState(struct timebaseState state)
{
	if (state.rate == 0.0)
		return state.anchorTime;
	return timeAtMasterTime(state.anchorTime, state.anchorMasterTime, state.rate, CMSyncGetTime(state.master));
}

static Float64 hostSeconds(void);
static void timebaseChangedAndUnlock(struct OpaqueCMTimebase *timebase, Float64 changeStart, Boolean jumped, Float64 oldEffectiveRate);

// CFNotificationCenter and NSNotificationCenter are not bridged in Darling, so post to both, as
// __MDQueryPostNotification in CoreServices/src/Metadata/MDQuery.c does.
static void postNotification(CFTypeRef object, CFStringRef name)
{
	CFNotificationCenterPostNotification(CFNotificationCenterGetLocalCenter(), name, object, NULL, true);

	void *(*getClass)(const char *) = dlsym(RTLD_DEFAULT, "objc_getClass");
	void *(*lookup)(const char *) = dlsym(RTLD_DEFAULT, "sel_registerName");
	void *msgSend = dlsym(RTLD_DEFAULT, "objc_msgSend");
	if (!getClass || !lookup || !msgSend)
		return;
	void *center = getClass("NSNotificationCenter");
	if (!center)
		return;
	center = ((void *(*)(void *, void *))msgSend)(center, lookup("defaultCenter"));
	((void (*)(void *, void *, CFStringRef, const void *, void *))msgSend)(center, lookup("postNotificationName:object:userInfo:"), name, object, NULL);
}

#pragma mark - Creating timebases

static OSStatus createTimebase(CFAllocatorRef allocator, CFTypeRef master, Boolean masterIsClock, CMTimebaseRef *timebaseOut)
{
	if (master == NULL || timebaseOut == NULL)
		return kCMTimebaseError_MissingRequiredParameter;
	if (masterIsClock ? !isClock(master) : asTimebase(master) == NULL)
		return kCMTimebaseError_InvalidParameter;
	struct OpaqueCMTimebase *timebase = CM_NEW(struct OpaqueCMTimebase *, CMTimebase_, allocator);
	if (timebase == NULL)
		return kCMTimebaseError_AllocationFailed;
	pthread_mutex_init(&timebase->lock, NULL);
	timebase->master = CFRetain(master);
	/* A new timebase has rate zero and time zero. */
	timebase->rate = 0.0;
	timebase->anchorTime = kCMTimeZero;
	timebase->anchorMasterTime = kCMTimeZero;
	if (!masterIsClock) {
		struct OpaqueCMTimebase *parent = (struct OpaqueCMTimebase *)master;
		pthread_mutex_lock(&timersLock);
		timebase->nextSibling = parent->children;
		parent->children = timebase;
		pthread_mutex_unlock(&timersLock);
	}
	*timebaseOut = timebase;
	return noErr;
}

OSStatus CMTimebaseCreateWithMasterClock(CFAllocatorRef allocator, CMClockRef masterClock, CMTimebaseRef *timebaseOut)
{
	return createTimebase(allocator, masterClock, true, timebaseOut);
}

OSStatus CMTimebaseCreateWithMasterTimebase(CFAllocatorRef allocator, CMTimebaseRef masterTimebase, CMTimebaseRef *timebaseOut)
{
	return createTimebase(allocator, masterTimebase, false, timebaseOut);
}

OSStatus CMTimebaseCreateWithSourceClock(CFAllocatorRef allocator, CMClockRef sourceClock, CMTimebaseRef *timebaseOut)
{
	return createTimebase(allocator, sourceClock, true, timebaseOut);
}

OSStatus CMTimebaseCreateWithSourceTimebase(CFAllocatorRef allocator, CMTimebaseRef sourceTimebase, CMTimebaseRef *timebaseOut)
{
	return createTimebase(allocator, sourceTimebase, false, timebaseOut);
}

#pragma mark - Masters

/* The immediate master of a timebase, or NULL for an argument that is not a timebase. */
static CFTypeRef copyMasterOf(CMTimebaseRef timebase)
{
	struct OpaqueCMTimebase *object = asTimebase(timebase);
	if (object == NULL)
		return NULL;
	pthread_mutex_lock(&object->lock);
	CFTypeRef master = CFRetain(object->master);
	pthread_mutex_unlock(&object->lock);
	return master;
}

/* The clock at the root of the chain of masters. */
static CFTypeRef copyUltimateMasterClock(CMTimebaseRef timebase)
{
	CFTypeRef master = copyMasterOf(timebase);
	while (asTimebase(master) != NULL) {
		CFTypeRef next = copyMasterOf((CMTimebaseRef)master);
		CFRelease(master);
		master = next;
	}
	return master;
}

/* For the Get functions, which do not retain: the timebase keeps the object alive until its master changes. */
static CFTypeRef borrowed(CFTypeRef object)
{
	if (object != NULL)
		CFRelease(object);
	return object;
}

/* The object if it is wanted, else NULL, releasing it. */
static CFTypeRef keepIf(CFTypeRef object, Boolean wanted)
{
	if (wanted)
		return object;
	if (object != NULL)
		CFRelease(object);
	return NULL;
}

CMTimebaseRef CMTimebaseCopyMasterTimebase(CMTimebaseRef timebase)
{
	CFTypeRef master = copyMasterOf(timebase);
	return (CMTimebaseRef)keepIf(master, asTimebase(master) != NULL);
}

CMClockRef CMTimebaseCopyMasterClock(CMTimebaseRef timebase)
{
	CFTypeRef master = copyMasterOf(timebase);
	return (CMClockRef)keepIf(master, isClock(master));
}

CMClockOrTimebaseRef CMTimebaseCopyMaster(CMTimebaseRef timebase) { return copyMasterOf(timebase); }
CMClockRef CMTimebaseCopyUltimateMasterClock(CMTimebaseRef timebase) { return (CMClockRef)copyUltimateMasterClock(timebase); }

CMTimebaseRef CMTimebaseGetMasterTimebase(CMTimebaseRef timebase) { return (CMTimebaseRef)borrowed(CMTimebaseCopyMasterTimebase(timebase)); }
CMClockRef CMTimebaseGetMasterClock(CMTimebaseRef timebase) { return (CMClockRef)borrowed(CMTimebaseCopyMasterClock(timebase)); }
CMClockOrTimebaseRef CMTimebaseGetMaster(CMTimebaseRef timebase) { return borrowed(copyMasterOf(timebase)); }
CMClockRef CMTimebaseGetUltimateMasterClock(CMTimebaseRef timebase) { return (CMClockRef)borrowed(copyUltimateMasterClock(timebase)); }

CMTimebaseRef CMTimebaseCopySourceTimebase(CMTimebaseRef timebase) { return CMTimebaseCopyMasterTimebase(timebase); }
CMClockRef CMTimebaseCopySourceClock(CMTimebaseRef timebase) { return CMTimebaseCopyMasterClock(timebase); }
CMClockOrTimebaseRef CMTimebaseCopySource(CMTimebaseRef timebase) { return CMTimebaseCopyMaster(timebase); }
CMClockRef CMTimebaseCopyUltimateSourceClock(CMTimebaseRef timebase) { return CMTimebaseCopyUltimateMasterClock(timebase); }

#pragma mark - Time

CMTime CMSyncGetTime(CMClockOrTimebaseRef clockOrTimebase)
{
	if (isClock(clockOrTimebase))
		return CMClockGetTime((CMClockRef)clockOrTimebase);
	/* GUESS: the documentation does not say what an object that is neither gives; an invalid time. */
	return CMTimebaseGetTime((CMTimebaseRef)clockOrTimebase);
}

CMTime CMTimebaseGetTime(CMTimebaseRef timebase)
{
	/* GUESS: the documentation lists no error result for the functions that return a time; an invalid time
	   stands for an argument that is not a timebase and for a master that gives no time. */
	struct OpaqueCMTimebase *object = asTimebase(timebase);
	if (object == NULL)
		return kCMTimeInvalid;
	SCOPED_STATE(state, object);
	return timeInState(state);
}

CMTime CMTimebaseGetTimeWithTimeScale(CMTimebaseRef timebase, CMTimeScale timescale, CMTimeRoundingMethod method)
{
	/* QUIRK: a timescale of 0 gives the time in the timescale it has (CMTimeConvertScale gives an invalid time
	   for it); a negative one gives an invalid time. Evidence: black-box observation on macOS 26.7.3 and
	   10.14.4, tier 2. Test: tests/src/coremedia_timebase.c, "timescale 0". */
	CMTime time = CMTimebaseGetTime(timebase);
	return timescale == 0 ? time : CMTimeConvertScale(time, timescale, method);
}

OSStatus CMTimebaseGetTimeAndRate(CMTimebaseRef timebase, CMTime *timeOut, Float64 *rateOut)
{
	struct OpaqueCMTimebase *object = asTimebase(timebase);
	if (object == NULL)
		return statusForBadTimebase(timebase);
	SCOPED_STATE(state, object);
	if (rateOut != NULL)
		*rateOut = state.rate;
	if (timeOut != NULL)
		*timeOut = timeInState(state);
	return noErr;
}

/* Sets the anchor and the rate in one step; the caller holds timersLock, which is released. Nothing is checked: macOS stores a rate that is not a number or is
   infinite and times that are not numeric, and the time of the timebase is then invalid or infinite
   (black-box observation on 26.7.3 and 10.14.4, tests/src/coremedia_timebase.c). */
static OSStatus setAnchorAndUnlock(struct OpaqueCMTimebase *timebase, const Float64 *rate, CMTime time, CMTime masterTime, Float64 changeStart)
{
	Float64 oldEffectiveRate = CMTimebaseGetEffectiveRate(timebase);
	pthread_mutex_lock(&timebase->lock);
	timebase->anchorTime = time;
	timebase->anchorMasterTime = masterTime;
	if (rate != NULL)
		timebase->rate = *rate;
	pthread_mutex_unlock(&timebase->lock);
	timebaseChangedAndUnlock(timebase, changeStart, true, oldEffectiveRate);
	return noErr;
}

/* The current time of the master; the caller holds timersLock, so the master is the one the anchor goes to. GUESS:
   a master that gives no time makes the setters fail with InvalidParameter. */
static OSStatus masterNow(struct OpaqueCMTimebase *timebase, CMTime *now)
{
	*now = CMSyncGetTime(timebase->master);
	return CMTIME_IS_NUMERIC(*now) ? noErr : kCMTimebaseError_InvalidParameter;
}

OSStatus CMTimebaseSetAnchorTime(CMTimebaseRef timebase, CMTime timebaseTime, CMTime immediateMasterTime)
{
	struct OpaqueCMTimebase *object = asTimebase(timebase);
	if (object == NULL)
		return statusForBadTimebase(timebase);
	pthread_mutex_lock(&timersLock);
	return setAnchorAndUnlock(object, NULL, timebaseTime, immediateMasterTime, hostSeconds());
}

OSStatus CMTimebaseSetTime(CMTimebaseRef timebase, CMTime time)
{
	struct OpaqueCMTimebase *object = asTimebase(timebase);
	if (object == NULL)
		return statusForBadTimebase(timebase);
	/* QUIRK: a time that is not numeric (invalid, infinite, indefinite) gives MissingRequiredParameter and
	   changes nothing. Evidence: black-box observation on macOS 26.7.3 and 10.14.4, tier 2. Test:
	   tests/src/coremedia_timebase.c, "SetTime with a non-numeric time". */
	if (!CMTIME_IS_NUMERIC(time))
		return kCMTimebaseError_MissingRequiredParameter;
	Float64 changeStart = hostSeconds();
	CMTime now;
	pthread_mutex_lock(&timersLock);
	OSStatus status = masterNow(object, &now);
	if (status == noErr)
		return setAnchorAndUnlock(object, NULL, time, now, changeStart);
	pthread_mutex_unlock(&timersLock);
	return status;
}

#pragma mark - Rate

Float64 CMTimebaseGetRate(CMTimebaseRef timebase)
{
	/* GUESS: the documentation does not say what the rate of an argument that is not a timebase is; 0.0. */
	struct OpaqueCMTimebase *object = asTimebase(timebase);
	if (object == NULL)
		return 0.0;
	SCOPED_STATE(state, object);
	return state.rate;
}

Float64 CMTimebaseGetEffectiveRate(CMTimebaseRef timebase)
{
	/* The product of the rates of the timebase and of all its master timebases (a clock runs at rate 1). */
	if (asTimebase(timebase) == NULL)
		return 0.0;
	Float64 rate = 1.0;
	CFTypeRef object = CFRetain(timebase);
	while (asTimebase(object) != NULL) {
		struct timebaseState state = stateOf((struct OpaqueCMTimebase *)object);
		rate *= state.rate;
		CFRelease(object);
		object = state.master;
	}
	CFRelease(object);
	return rate;
}

OSStatus CMTimebaseSetRateAndAnchorTime(CMTimebaseRef timebase, Float64 rate, CMTime timebaseTime, CMTime immediateMasterTime)
{
	struct OpaqueCMTimebase *object = asTimebase(timebase);
	if (object == NULL)
		return statusForBadTimebase(timebase);
	/* QUIRK: a master time that is not valid (a flag-less time) gives InvalidParameter and changes nothing.
	   Evidence: black-box observation on macOS 26.7.3 and 10.14.4, tier 2. Test: tests/src/coremedia_timebase.c,
	   "SetRateAndAnchorTime with an invalid master time". */
	if (!CMTIME_IS_VALID(immediateMasterTime))
		return kCMTimebaseError_InvalidParameter;
	pthread_mutex_lock(&timersLock);
	return setAnchorAndUnlock(object, &rate, timebaseTime, immediateMasterTime, hostSeconds());
}

OSStatus CMTimebaseSetRate(CMTimebaseRef timebase, Float64 rate)
{
	/* The documented equivalent is CMTimebaseSetRateAndAnchorTime(timebase, rate, CMTimebaseGetTime(timebase),
	   the master's time), without the time jump notification. The time is taken at the master time that
	   becomes the anchor, so the timebase does not move across the change. */
	struct OpaqueCMTimebase *object = asTimebase(timebase);
	if (object == NULL)
		return statusForBadTimebase(timebase);
	Float64 changeStart = hostSeconds();
	CMTime now;
	pthread_mutex_lock(&timersLock);
	OSStatus status = masterNow(object, &now);
	if (status != noErr) {
		pthread_mutex_unlock(&timersLock);
		return status;
	}
	Float64 oldEffectiveRate = CMTimebaseGetEffectiveRate(object);
	pthread_mutex_lock(&object->lock);
	CMTime time = object->rate == 0.0 ? object->anchorTime
		: timeAtMasterTime(object->anchorTime, object->anchorMasterTime, object->rate, now);
	object->anchorTime = time;
	object->anchorMasterTime = now;
	object->rate = rate;
	pthread_mutex_unlock(&object->lock);
	timebaseChangedAndUnlock(object, changeStart, false, oldEffectiveRate);
	return noErr;
}

#pragma mark - Changing the master

static CMTime timeAtRootTime(CFTypeRef object, CMTime rootTime);

/* The time and the rate of the timebase stay as they are: it is anchored again, at its current time and at the time
   the new master reads at that same instant. GUESS: the documentation gives no error results; a cycle and a master
   that gives no time are InvalidParameter, and setting the current master again changes and posts nothing. */
static OSStatus setMaster(CMTimebaseRef timebase, CFTypeRef master, Boolean masterIsClock)
{
	struct OpaqueCMTimebase *object = asTimebase(timebase);
	if (object == NULL)
		return statusForBadTimebase(timebase);
	if (master == NULL)
		return kCMTimebaseError_MissingRequiredParameter;
	if (masterIsClock ? !isClock(master) : asTimebase(master) == NULL)
		return kCMTimebaseError_InvalidParameter;
	Float64 changeStart = hostSeconds();
	pthread_mutex_lock(&timersLock);
	OSStatus status = noErr;
	/* Masters are stable under timersLock, so the chain can be walked without the timebase locks. */
	for (CFTypeRef link = master; asTimebase(link) != NULL; link = ((struct OpaqueCMTimebase *)link)->master)
		if (link == (CFTypeRef)object)
			status = kCMTimebaseError_InvalidParameter;
	if (status == noErr && !CMTIME_IS_NUMERIC(CMSyncGetTime(master)))
		status = kCMTimebaseError_InvalidParameter;
	CFTypeRef old = object->master;
	if (status != noErr || old == master) {
		pthread_mutex_unlock(&timersLock);
		return status;
	}
	CMTime rootTime = CMClockGetTime(CMClockGetHostTimeClock());
	CMTime time = timeAtRootTime(object, rootTime);
	CMTime masterTime = timeAtRootTime(master, rootTime);
	Float64 oldEffectiveRate = CMTimebaseGetEffectiveRate(object);
	if (asTimebase(old) != NULL)
		unlinkChild(object);
	pthread_mutex_lock(&object->lock);
	object->master = CFRetain(master);
	object->anchorTime = time;
	object->anchorMasterTime = masterTime;
	pthread_mutex_unlock(&object->lock);
	if (!masterIsClock) {
		struct OpaqueCMTimebase *parent = (struct OpaqueCMTimebase *)master;
		object->nextSibling = parent->children;
		parent->children = object;
	}
	timebaseChangedAndUnlock(object, changeStart, false, oldEffectiveRate);
	/* Outside the locks: releasing the last reference to a timebase takes timersLock. */
	CFRelease(old);
	postNotification(timebase, kCMTimebaseNotification_SourceDidChange);
	postNotification(timebase, kCMTimebaseNotification_MasterDidChange);
	return noErr;
}

OSStatus CMTimebaseSetSourceClock(CMTimebaseRef timebase, CMClockRef newSourceClock)
{
	return setMaster(timebase, newSourceClock, true);
}

OSStatus CMTimebaseSetSourceTimebase(CMTimebaseRef timebase, CMTimebaseRef newSourceTimebase)
{
	return setMaster(timebase, newSourceTimebase, false);
}

OSStatus CMTimebaseSetMasterClock(CMTimebaseRef timebase, CMClockRef newMasterClock)
{
	return setMaster(timebase, newMasterClock, true);
}

OSStatus CMTimebaseSetMasterTimebase(CMTimebaseRef timebase, CMTimebaseRef newMasterTimebase)
{
	return setMaster(timebase, newMasterTimebase, false);
}

#pragma mark - Synchronising clocks and timebases

/* The time of a clock or timebase when the clock at the root of the chain of masters reads rootTime. */
static CMTime timeAtRootTime(CFTypeRef object, CMTime rootTime)
{
	struct OpaqueCMTimebase *timebase = asTimebase(object);
	if (timebase == NULL)
		return isClock(object) ? rootTime : kCMTimeInvalid;
	SCOPED_STATE(state, timebase);
	if (state.rate == 0.0)
		return state.anchorTime;
	return timeAtMasterTime(state.anchorTime, state.anchorMasterTime, state.rate, timeAtRootTime(state.master, rootTime));
}

/* The time of the root clock at which a clock or timebase reads time: the reverse of timeAtRootTime. GUESS: a
   stopped timebase passes through no root times, so its time has none and the result is an invalid time. */
static CMTime rootTimeAtTime(CFTypeRef object, CMTime time)
{
	struct OpaqueCMTimebase *timebase = asTimebase(object);
	if (timebase == NULL)
		return isClock(object) ? time : kCMTimeInvalid;
	SCOPED_STATE(state, timebase);
	if (state.rate == 0.0)
		return kCMTimeInvalid;
	CMTime masterTime = CMTimeAdd(state.anchorMasterTime, scaledByRate(CMTimeSubtract(time, state.anchorTime), state.rate, true));
	return rootTimeAtTime(state.master, masterTime);
}

#pragma mark - Timers

static Float64 hostSeconds(void)
{
	return CMTimeGetSeconds(CMClockGetTime(CMClockGetHostTimeClock()));
}

/* The host time in seconds at which the timebase reads the time; INFINITY when it never does: the time is not
   numeric, or the timebase does not move. */
static Float64 hostSecondsAtTime(struct OpaqueCMTimebase *timebase, CMTime time)
{
	if (!CMTIME_IS_NUMERIC(time))
		return INFINITY;
	CMTime hostTime = rootTimeAtTime(timebase, time);
	return CMTIME_IS_NUMERIC(hostTime) ? CMTimeGetSeconds(hostTime) : INFINITY;
}

/* Sets the timer to a host time, which can be in the past: it then fires at once. */
static void setDue(struct managedTimer *timer, Float64 due)
{
	Float64 delay = fmin(due - hostSeconds(), kCMTimebaseVeryLongCFTimeInterval);

	timer->due = due;
	if (timer->source != NULL) {
		dispatch_time_t start = isinf(due) ? DISPATCH_TIME_FOREVER
			: dispatch_time(DISPATCH_TIME_NOW, delay > 0.0 ? (int64_t)(delay * NSEC_PER_SEC) : 0);
		dispatch_source_set_timer(timer->source, start, DISPATCH_TIME_FOREVER, 0);
	} else {
		/* This also wakes the run loop the timer is attached to. */
		CFRunLoopTimerSetNextFireDate(timer->timer, CFAbsoluteTimeGetCurrent() + delay);
	}
}

/* Whether a run loop timer was invalidated or a dispatch source cancelled. */
static Boolean isCancelled(const struct managedTimer *timer)
{
	return timer->source != NULL ? dispatch_source_testcancel(timer->source) != 0 : !CFRunLoopTimerIsValid(timer->timer);
}

/* Moves the timers of a timebase and of its children after a change that began at the host time changeStart. jumped:
   the time of the timebase was set, not only its rate. Cancelled timers are moved to the list of removed ones. The
   caller holds timersLock.
   QUIRK: a change that puts the fire time behind the timebase does not fire the timer, while a fire time that is
   set in the past fires at once. The fire time is kept when the timer has fired, so it fires again when a change puts
   that time ahead. A timer that is due, but that its run loop or queue has not got to, still fires after a change of
   the rate, but not after a jump or when the timebase stops. Not documented. Evidence: black-box observation on macOS
   26.7.3, tier 2. Test: tests/src/coremedia_timebase_timers.c. GUESS: a fire time that is reached between changeStart
   and now fires; only a fire time equal to the time at the change was observed, and that fires.
   GUESS: setting an anchor counts as a jump even when the time stays the same; only a jump far ahead was observed. */
static void moveTimers(struct OpaqueCMTimebase *timebase, Float64 changeStart, Boolean jumped, struct managedTimer **removed)
{
	struct managedTimer **link = &timebase->timers;

	while (*link != NULL) {
		struct managedTimer *timer = *link;
		if (isCancelled(timer)) {
			*link = timer->next;
			timer->next = *removed;
			*removed = timer;
			continue;
		}
		if (CMTIME_IS_NUMERIC(timer->fireTime)) {
			Float64 due = hostSecondsAtTime(timebase, timer->fireTime), now = hostSeconds();
			if (due > now || timer->due > now || jumped)
				setDue(timer, due >= changeStart ? due : INFINITY);
		}
		link = &timer->next;
	}
	for (struct OpaqueCMTimebase *child = timebase->children; child != NULL; child = child->nextSibling)
		moveTimers(child, changeStart, jumped, removed);
}

/* GAP: the timebases derived from this one change their effective rate too and are not notified: they are not
   retained by their master, and one being finalized cannot be retained to post after the unlock. */
static void timebaseChangedAndUnlock(struct OpaqueCMTimebase *timebase, Float64 changeStart, Boolean jumped, Float64 oldEffectiveRate)
{
	Float64 rate = CMTimebaseGetEffectiveRate(timebase);
	struct managedTimer *removed = NULL;

	moveTimers(timebase, changeStart, jumped, &removed);
	pthread_mutex_unlock(&timersLock);
	releaseTimers(removed);
	if (rate != oldEffectiveRate && !(isnan(rate) && isnan(oldEffectiveRate)))
		postNotification(timebase, kCMTimebaseNotification_EffectiveRateChanged);
}

/* The link to the entry of a timer or source in the list of its timebase, or to the end of the list. The caller
   holds timersLock. */
static struct managedTimer **findTimer(struct OpaqueCMTimebase *timebase, CFRunLoopTimerRef timer, dispatch_source_t source)
{
	struct managedTimer **link = &timebase->timers;
	while (*link != NULL && ((*link)->timer != timer || (*link)->source != source))
		link = &(*link)->next;
	return link;
}

/* Adding a timer again succeeds and changes nothing; one removal is then enough (observed on macOS 26.7.3). */
static OSStatus addTimer(CMTimebaseRef timebase, CFRunLoopTimerRef timer, dispatch_source_t source)
{
	struct OpaqueCMTimebase *object = asTimebase(timebase);
	if (object == NULL)
		return statusForBadTimebase(timebase);
	struct managedTimer *added = calloc(1, sizeof(*added));
	if (added == NULL)
		return kCMTimebaseError_AllocationFailed;
	added->fireTime = kCMTimeInvalid;
	if (source != NULL) {
		dispatch_retain(source);
		added->source = source;
	} else {
		added->timer = (CFRunLoopTimerRef)CFRetain(timer);
	}
	pthread_mutex_lock(&timersLock);
	struct managedTimer **link = findTimer(object, timer, source);
	if (*link == NULL) {
		*link = added;
		setDue(added, INFINITY);
		added = NULL;
	}
	pthread_mutex_unlock(&timersLock);
	releaseTimers(added);
	return noErr;
}

static OSStatus removeTimer(CMTimebaseRef timebase, CFRunLoopTimerRef timer, dispatch_source_t source)
{
	struct OpaqueCMTimebase *object = asTimebase(timebase);
	if (object == NULL || (timer == NULL && source == NULL))
		return object == NULL ? statusForBadTimebase(timebase) : kCMTimebaseError_MissingRequiredParameter;
	pthread_mutex_lock(&timersLock);
	struct managedTimer **link = findTimer(object, timer, source), *removed = *link;
	if (removed != NULL) {
		*link = removed->next;
		removed->next = NULL;
		setDue(removed, INFINITY);
	}
	pthread_mutex_unlock(&timersLock);
	releaseTimers(removed);
	return removed != NULL ? noErr : kCMTimebaseError_InvalidParameter;
}

/* Sets the time of the timebase at which the timer fires, or makes it fire immediately. A cancelled timer counts as
   one that was not added (observed on macOS 26.7.3). */
static OSStatus setTimer(CMTimebaseRef timebase, CFRunLoopTimerRef timer, dispatch_source_t source, Boolean immediately, CMTime fireTime)
{
	struct OpaqueCMTimebase *object = asTimebase(timebase);
	if (object == NULL || (timer == NULL && source == NULL))
		return object == NULL ? statusForBadTimebase(timebase) : kCMTimebaseError_MissingRequiredParameter;
	pthread_mutex_lock(&timersLock);
	struct managedTimer *found = *findTimer(object, timer, source);
	if (found != NULL && isCancelled(found))
		found = NULL;
	if (found != NULL) {
		found->fireTime = immediately ? kCMTimeInvalid : fireTime;
		setDue(found, immediately ? hostSeconds() : hostSecondsAtTime(object, fireTime));
	}
	pthread_mutex_unlock(&timersLock);
	return found != NULL ? noErr : kCMTimebaseError_InvalidParameter;
}

OSStatus CMTimebaseAddTimer(CMTimebaseRef timebase, CFRunLoopTimerRef timer, CFRunLoopRef runloop)
{
	if (timer == NULL || runloop == NULL)
		return kCMTimebaseError_MissingRequiredParameter;
	/* QUIRK: the documentation asks for an interval of at least kCMTimebaseVeryLongCFTimeInterval, but a day is
	   enough. Evidence: black-box observation on macOS 26.7.3 in whole seconds, tier 2. Test:
	   tests/src/coremedia_timebase_timers.c. */
	if (CFRunLoopTimerGetInterval(timer) < 86400.0)
		return kCMTimebaseError_TimerIntervalTooShort;
	return addTimer(timebase, timer, NULL);
}

OSStatus CMTimebaseRemoveTimer(CMTimebaseRef timebase, CFRunLoopTimerRef timer)
{
	return removeTimer(timebase, timer, NULL);
}

OSStatus CMTimebaseSetTimerNextFireTime(CMTimebaseRef timebase, CFRunLoopTimerRef timer, CMTime fireTime, uint32_t flags)
{
	return setTimer(timebase, timer, NULL, false, fireTime);
}

OSStatus CMTimebaseSetTimerToFireImmediately(CMTimebaseRef timebase, CFRunLoopTimerRef timer)
{
	return setTimer(timebase, timer, NULL, true, kCMTimeInvalid);
}

OSStatus CMTimebaseAddTimerDispatchSource(CMTimebaseRef timebase, dispatch_source_t timerSource)
{
	return timerSource == NULL ? kCMTimebaseError_MissingRequiredParameter : addTimer(timebase, NULL, timerSource);
}

OSStatus CMTimebaseRemoveTimerDispatchSource(CMTimebaseRef timebase, dispatch_source_t timerSource)
{
	return removeTimer(timebase, NULL, timerSource);
}

OSStatus CMTimebaseSetTimerDispatchSourceNextFireTime(CMTimebaseRef timebase, dispatch_source_t timerSource, CMTime fireTime, uint32_t flags)
{
	return setTimer(timebase, NULL, timerSource, false, fireTime);
}

OSStatus CMTimebaseSetTimerDispatchSourceToFireImmediately(CMTimebaseRef timebase, dispatch_source_t timerSource)
{
	return setTimer(timebase, NULL, timerSource, true, kCMTimeInvalid);
}

#pragma mark - Clocks and timebases together

static Boolean isClockOrTimebase(CFTypeRef object)
{
	return isClock(object) || asTimebase(object) != NULL;
}

CMTime CMSyncConvertTime(CMTime time, CMClockOrTimebaseRef fromClockOrTimebase, CMClockOrTimebaseRef toClockOrTimebase)
{
	/* Observed on macOS 26.7.3 and 10.14.4 (tests/src/coremedia_sync.c): NULL objects and a time that is not
	   numeric (invalid, infinite, indefinite) give an invalid time; the same object leaves the time as it is;
	   from a stopped timebase there is no time on the other side, to one the result is its fixed time. An
	   object that is neither a clock nor a timebase crashes macOS and gives an invalid time here. */
	if (!isClockOrTimebase(fromClockOrTimebase) || !isClockOrTimebase(toClockOrTimebase) || !CMTIME_IS_NUMERIC(time))
		return kCMTimeInvalid;
	if (fromClockOrTimebase == toClockOrTimebase)
		return time;
	/* The only clock is the host time clock, so the two always have a common master and the conversion is made
	   purely from the rates and anchors, through the time of that clock. */
	CMTime rootTime = rootTimeAtTime(fromClockOrTimebase, time);
	return CMTIME_IS_NUMERIC(rootTime) ? timeAtRootTime(toClockOrTimebase, rootTime) : kCMTimeInvalid;
}

/* The rate of a relative to b: the ratio of their rates relative to the common root clock. */
static Float64 relativeRate(CFTypeRef a, CFTypeRef b)
{
	if (a == b)
		return 1.0;
	Float64 rateOfA = asTimebase(a) != NULL ? CMTimebaseGetEffectiveRate((CMTimebaseRef)a) : 1.0;
	Float64 rateOfB = asTimebase(b) != NULL ? CMTimebaseGetEffectiveRate((CMTimebaseRef)b) : 1.0;
	/* The rate of anything moving relative to a stopped timebase is a NaN, as documented; that of a stopped
	   one relative to another stopped one is too (black-box observation on macOS, tests/src/coremedia_sync.c). */
	return rateOfB == 0.0 ? NAN : rateOfA / rateOfB;
}

Float64 CMSyncGetRelativeRate(CMClockOrTimebaseRef ofClockOrTimebase, CMClockOrTimebaseRef relativeToClockOrTimebase)
{
	/* NULL gives a NaN on macOS (tests/src/coremedia_sync.c); so does an object that is neither a clock nor a
	   timebase here, where macOS crashes. */
	if (!isClockOrTimebase(ofClockOrTimebase) || !isClockOrTimebase(relativeToClockOrTimebase))
		return NAN;
	return relativeRate(ofClockOrTimebase, relativeToClockOrTimebase);
}

OSStatus CMSyncGetRelativeRateAndAnchorTime(CMClockOrTimebaseRef ofClockOrTimebase, CMClockOrTimebaseRef relativeToClockOrTimebase,
	Float64 *outRelativeRate, CMTime *outOfClockOrTimebaseAnchorTime, CMTime *outRelativeToClockOrTimebaseAnchorTime)
{
	if (ofClockOrTimebase == NULL || relativeToClockOrTimebase == NULL)
		return kCMSyncError_MissingRequiredParameter;
	if (!isClockOrTimebase(ofClockOrTimebase) || !isClockOrTimebase(relativeToClockOrTimebase))
		return kCMSyncError_InvalidParameter;
	Float64 rate = 1.0;
	CMTime ofAnchor = kCMTimeZero, relativeToAnchor = kCMTimeZero;
	if (ofClockOrTimebase != relativeToClockOrTimebase) {
		/* The rate relative to a timebase that stands still cannot be given: kCMSyncError_RateMustBeNonZero.
		   Outputs are left alone then. */
		Float64 relativeToRate = asTimebase(relativeToClockOrTimebase) != NULL
			? CMTimebaseGetEffectiveRate((CMTimebaseRef)relativeToClockOrTimebase) : 1.0;
		if (relativeToRate == 0.0)
			return kCMSyncError_RateMustBeNonZero;
		rate = relativeRate(ofClockOrTimebase, relativeToClockOrTimebase);
		/* QUIRK: which instant the two anchor times belong to is not documented. Black-box observation on macOS
		   26.7.3 and 10.14.4 (tier 2, tests/src/coremedia_sync.c): when the second object is a clock the anchors
		   are the anchor of the first and the time of the clock at that instant; otherwise the instant at which
		   the second object reads zero: the time of the first then, and zero. The same object is zero and
		   zero. (26.7.3 also takes the anchor of the first when the second is its master timebase, and 10.14.4
		   does not; the older behaviour is followed.) */
		struct OpaqueCMTimebase *of = asTimebase(ofClockOrTimebase);
		if (of != NULL && isClock(relativeToClockOrTimebase)) {
			SCOPED_STATE(state, of);
			ofAnchor = state.anchorTime;
			CMTime rootTime = rootTimeAtTime(state.master, state.anchorMasterTime);
			relativeToAnchor = CMTIME_IS_NUMERIC(rootTime) ? timeAtRootTime(relativeToClockOrTimebase, rootTime) : kCMTimeInvalid;
		} else {
			ofAnchor = CMSyncConvertTime(kCMTimeZero, relativeToClockOrTimebase, ofClockOrTimebase);
		}
	}
	if (outRelativeRate != NULL)
		*outRelativeRate = rate;
	if (outOfClockOrTimebaseAnchorTime != NULL)
		*outOfClockOrTimebaseAnchorTime = ofAnchor;
	if (outRelativeToClockOrTimebaseAnchorTime != NULL)
		*outRelativeToClockOrTimebaseAnchorTime = relativeToAnchor;
	return noErr;
}

Boolean CMSyncMightDrift(CMClockOrTimebaseRef clockOrTimebase1, CMClockOrTimebaseRef clockOrTimebase2)
{
	/* Two timebases can drift when the clocks at their roots can. The host time clock is the only clock, so
	   they never can. QUIRK: NULL for either argument gives true. Evidence: black-box observation on macOS
	   26.7.3 and 10.14.4, tier 2 (CMSyncMightDrift(NULL, timebase) and (NULL, NULL) are 1, timebases against
	   each other and the clock 0). Test: tests/src/coremedia_sync.c, "CMSyncMightDrift with NULL". */
	return clockOrTimebase1 == NULL || clockOrTimebase2 == NULL;
}
