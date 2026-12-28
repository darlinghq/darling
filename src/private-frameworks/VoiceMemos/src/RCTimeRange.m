// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <CoreMedia/CoreMedia.h>
#include <float.h>
#include <math.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// Begin and end in seconds
typedef struct {
	NSTimeInterval begin, end;
} RCTimeRange;

EXPORT const RCTimeRange RCTimeRangeZero = { 0, 0 };
EXPORT const RCTimeRange RCTimeRangeEverything = { -DBL_MAX, DBL_MAX };
EXPORT const RCTimeRange RCTimeRangeInvalid = { DBL_MAX, -DBL_MAX };

EXPORT RCTimeRange RCTimeRangeMake(NSTimeInterval begin, NSTimeInterval end)
{
	return (RCTimeRange){ begin, end };
}

EXPORT RCTimeRange RCTimeRangeFromCMTimeRange(CMTimeRange range)
{
	return RCTimeRangeMake(CMTimeGetSeconds(range.start), CMTimeGetSeconds(CMTimeRangeGetEnd(range)));
}

EXPORT NSTimeInterval RCTimeRangeDeltaWithExactPrecision(RCTimeRange range)
{
	return range.end - range.begin;
}

// Rounded to four decimals
EXPORT NSTimeInterval RCTimeRangeDeltaWithUIPrecision(RCTimeRange range)
{
	return round((range.end - range.begin) * 1e4) / 1e4;
}

EXPORT NSTimeInterval RCTimeRangeDelta(RCTimeRange range)
{
	return RCTimeRangeDeltaWithUIPrecision(range);
}

EXPORT NSTimeInterval RCTimeRangeGetMidTime(RCTimeRange range)
{
	return (range.begin + range.end) / 2;
}

EXPORT BOOL RCTimeRangeEqualToTimeRange(RCTimeRange a, RCTimeRange b)
{
	return fabs(a.begin - b.begin) < FLT_EPSILON && fabs(a.end - b.end) < FLT_EPSILON;
}

EXPORT BOOL RCTimeRangeContainsTime(RCTimeRange range, NSTimeInterval time)
{
	return time >= range.begin && time <= range.end;
}

EXPORT BOOL RCTimeRangeContainsRange(RCTimeRange range, RCTimeRange other)
{
	return other.begin >= range.begin && other.end <= range.end;
}

// Ranges that only touch each other intersect.
EXPORT BOOL RCTimeRangeIntersectsRange(RCTimeRange a, RCTimeRange b)
{
	return a.begin <= b.end && b.begin <= a.end;
}

EXPORT RCTimeRange RCTimeRangeIntersectTimeRange(RCTimeRange a, RCTimeRange b)
{
	RCTimeRange range = { a.begin < b.begin ? b.begin : a.begin, a.end < b.end ? a.end : b.end };
	return range.end < range.begin ? RCTimeRangeInvalid : range;
}

EXPORT NSTimeInterval RCTimeRangeConstrainTime(RCTimeRange range, NSTimeInterval time)
{
	NSTimeInterval late = range.begin < time ? time : range.begin;
	return late < range.end ? late : range.end;
}

// GUESS: our own form, as in NSStringFromRange. macOS has another one.
EXPORT NSString *NSStringFromRCTimeRange(RCTimeRange range)
{
	return [NSString stringWithFormat:@"{%g, %g}", range.begin, range.end];
}

// GUESS: a time that is negative, no number or too large counts as 0.
static NSTimeInterval shownTime(NSTimeInterval time)
{
	return time >= 0 && time < 1e14 ? time : 0;
}

static NSString *durationText(NSTimeInterval duration, BOOL padded)
{
	long seconds = shownTime(duration), hours = seconds / 3600, minutes = seconds / 60 % 60;
	if (hours) return [NSString stringWithFormat:@"%ld:%02ld:%02ld", hours, minutes, seconds % 60];
	return [NSString stringWithFormat:padded ? @"%02ld:%02ld" : @"%ld:%02ld", minutes, seconds % 60];
}

// 0:05, 12:34 or 1:02:05
EXPORT NSString *RCLocalizedDuration(NSTimeInterval duration)
{
	return durationText(duration, NO);
}

// 00:05, 12:34 or 1:02:05. Nothing is hidden here: from about one minute on macOS
// gives another text for a hidden component, which we do not know.
EXPORT NSString *RCLocalizedDurationWithHiddenComponents(NSTimeInterval duration, NSInteger hidden)
{
	return durationText(duration, YES);
}

// Seconds and hundredths, which are cut off. There are minutes from three components on, and hours from four on.
// Not all arguments are known: some calls gave other texts on macOS.
// GUESS: two components from one minute on, and three from ten hours on.
EXPORT NSString *RCLocalizedPlaybackTimeWithMinimumComponents(NSTimeInterval time, NSInteger components)
{
	long hundredths = floor(shownTime(time) * 100), seconds = hundredths / 100;
	hundredths %= 100;
	if (components >= 4) return [NSString stringWithFormat:@"%ld:%02ld:%02ld.%02ld", seconds / 3600, seconds / 60 % 60, seconds % 60, hundredths];
	if (components == 3) return [NSString stringWithFormat:@"%02ld:%02ld.%02ld", seconds / 60, seconds % 60, hundredths];
	return [NSString stringWithFormat:@"%02ld.%02ld", seconds, hundredths];
}

EXPORT NSString *RCLocalizedPlaybackTime(NSTimeInterval time)
{
	return RCLocalizedPlaybackTimeWithMinimumComponents(time, 3);
}
