// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <Intents/Intents.h>
#import <darling-stub-class.h>
#include <math.h>
#include <os/log.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

EXPORT NSString *const MTTimerManagerFiringTimerChanged = @"MTTimerManagerFiringTimerChanged";
EXPORT NSString *const MTTimerManagerPreferencesChanged = @"MTTimerManagerPreferencesChanged";
EXPORT NSString *const MTTimerManagerStateReset = @"MTTimerManagerStateReset";
EXPORT NSString *const MTTimerManagerTimersChanged = @"MTTimerManagerTimersChanged";

// GUESS: the texts are the names. On macOS they are longer.
EXPORT NSString *const MobileTimerFrameworkPreferencesChanged = @"MobileTimerFrameworkPreferencesChanged";
EXPORT NSString *const kMTCAClockAlarmActivations = @"kMTCAClockAlarmActivations";
EXPORT NSString *const kMTCAClockAlarmDeactivations = @"kMTCAClockAlarmDeactivations";
EXPORT NSString *const kMTCAStopwatchLaps = @"kMTCAStopwatchLaps";
EXPORT NSString *const kMTCAStopwatchPauses = @"kMTCAStopwatchPauses";
EXPORT NSString *const kMTCAStopwatchResets = @"kMTCAStopwatchResets";
EXPORT NSString *const kMTCAStopwatchStarts = @"kMTCAStopwatchStarts";
EXPORT NSString *const kMTCATimerCancels = @"kMTCATimerCancels";
EXPORT NSString *const kMTCATimerPauses = @"kMTCATimerPauses";
EXPORT NSString *const kMTCATimerResumes = @"kMTCATimerResumes";
EXPORT NSString *const kMTCATimerStarts = @"kMTCATimerStarts";
EXPORT NSString *const kMTCAWorldClockAdds = @"kMTCAWorldClockAdds";
EXPORT NSString *const kMTCAWorldClockRemoves = @"kMTCAWorldClockRemoves";
EXPORT NSString *const kStartTimerActionID = @"kStartTimerActionID";
EXPORT NSString *const kStopTimerActionID = @"kStopTimerActionID";

// Stubs: the methods of these classes are not known.
DARLING_STUB_CLASS(ClockManager)
DARLING_STUB_CLASS(MTAlarm)
DARLING_STUB_CLASS(MTAlarmDataSource)
DARLING_STUB_CLASS(MTAlarmManager)
DARLING_STUB_CLASS(MTAnalytics)
DARLING_STUB_CLASS(MTDateFormatting)
DARLING_STUB_CLASS(MTSound)
DARLING_STUB_CLASS(MTStopwatch)
DARLING_STUB_CLASS(MTStopwatchManager)
DARLING_STUB_CLASS(MTTimer)
DARLING_STUB_CLASS(MTTimerDataSource)
DARLING_STUB_CLASS(MTTimerManager)
DARLING_STUB_CLASS(MTUserNotificationAppDelegate)
DARLING_STUB_CLASS(MTWidgetUtilities)
DARLING_STUB_CLASS(WorldClockCity)
DARLING_STUB_CLASS(WorldClockManager)
DARLING_STUB_SUBCLASS(MTMutableAlarm, MTAlarm)
DARLING_STUB_SUBCLASS(MTMutableTimer, MTTimer)
DARLING_STUB_CLASS_OF(MTCreateAlarmIntent, INIntent)
DARLING_STUB_CLASS_OF(MTDisableAlarmIntent, INIntent)
DARLING_STUB_CLASS_OF(MTEnableAlarmIntent, INIntent)
DARLING_STUB_CLASS_OF(MTToggleAlarmIntent, INIntent)
DARLING_STUB_CLASS_OF(MTUpdateAlarmIntent, INIntent)

// A time of the stopwatch in seconds, with hundredths, which are cut off and not rounded: 1.13 gives 12 of them, as on macOS.
// Hours are only there from one hour on. A time that is negative or no number counts as 0 here.
EXPORT NSString *FormatTime(NSTimeInterval time)
{
	if (!(time >= 0 && time < 1e16)) time = 0;
	long seconds = time, hundredths = (time - seconds) * 100, hours = seconds / 3600;
	NSString *rest = [NSString stringWithFormat:@"%02ld:%02ld.%02ld", seconds / 60 % 60, seconds % 60, hundredths];
	return hours ? [NSString stringWithFormat:@"%ld:%@", hours, rest] : rest;
}

// FormatTime keeps nothing here that could be reset.
EXPORT void ResetTimeFormatter(void)
{
}

// The days on which an alarm repeats: bit 0 is Monday, bit 6 Sunday. The wording is Darling's own.
// The names of the days are in the language of the user, the rest is English.
EXPORT NSString *DetailDateMaskToString(unsigned int mask)
{
	if ((mask & 0x7f) == 0x7f) return @"Daily";
	NSArray *names = [[[[NSDateFormatter alloc] init] autorelease] weekdaySymbols];
	NSMutableArray *days = [NSMutableArray array];
	for (int day = 0; day < 7; day++)
		if (mask & 1u << day) [days addObject:[names objectAtIndex:(day + 1) % 7]];
	return [days componentsJoinedByString:@", "];
}

// On macOS the result also depends on something else that is not known: the same masks gave nil or a text.
EXPORT NSString *DateMaskToString(unsigned int mask)
{
	return DetailDateMaskToString(mask);
}

// A block that gives the current date
EXPORT NSDate *(^MTCurrentDateProvider(void))(void)
{
	static NSDate *(^const provider)(void) = ^{ return [NSDate date]; };
	return provider;
}

// One log for each category. What the categories mean is not known.
EXPORT os_log_t MTLogForCategory(NSInteger category)
{
	enum { count = 11 };
	static os_log_t logs[count];
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		for (int i = 0; i < count; i++) logs[i] = os_log_create("org.darlinghq.MobileTimer", [[NSString stringWithFormat:@"category %d", i] UTF8String]);
	});
	return category >= 0 && category < count ? logs[category] : NULL;
}

// The answers of a Mac
EXPORT BOOL MTIdiomIpad(void)
{
	return NO;
}

EXPORT BOOL MTShouldHandleForBedtime(void)
{
	return YES;
}

// Private selector observed at runtime; MobileTimer ownership, category name,
// and NSUserActivity configuration are unmeasured guesses.
@implementation NSUserActivity (MTUtilities)

+ (NSUserActivity *)mtUserActivityWithActivityType:(NSString *)activityType title:(NSString *)title
{
	NSUserActivity *activity = [[[self alloc] initWithActivityType:(activityType ?: @"")] autorelease];
	activity.title = title;
	return activity;
}

@end
