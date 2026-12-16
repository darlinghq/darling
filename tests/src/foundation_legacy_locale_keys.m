// Copyright (C) 2026 Lubos Dolezel
//
// The keys of the locale dictionaries of the early releases of Mac OS X (NSTimeDateFormatString and its siblings) are
// exported by Foundation, each a string equal to its own name. Programs built for those releases bind them
// (NSShortTimeDateFormatString, for one) through Cocoa. Values observed on Mac OS X 10.14 (i386 and x86_64).
#import <Foundation/NSAutoreleasePool.h>
#import <Foundation/NSString.h>
#import <Foundation/NSUserDefaults.h>
#include <stdio.h>

static int failures;

static void checkKey(NSString *name, NSString *value)
{
	int ok = value != nil && [value isKindOfClass:[NSString class]] && [value isEqualToString:name];
	if (!ok) {
		printf("FAIL: %s\n", [name UTF8String]);
		failures++;
	}
}

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	checkKey(@"NSTimeDateFormatString", NSTimeDateFormatString);
	checkKey(@"NSShortTimeDateFormatString", NSShortTimeDateFormatString);
	checkKey(@"NSTimeFormatString", NSTimeFormatString);
	checkKey(@"NSDateFormatString", NSDateFormatString);
	checkKey(@"NSShortDateFormatString", NSShortDateFormatString);
	checkKey(@"NSMonthNameArray", NSMonthNameArray);
	checkKey(@"NSShortMonthNameArray", NSShortMonthNameArray);
	checkKey(@"NSWeekDayNameArray", NSWeekDayNameArray);
	checkKey(@"NSShortWeekDayNameArray", NSShortWeekDayNameArray);
	checkKey(@"NSAMPMDesignation", NSAMPMDesignation);
	checkKey(@"NSDecimalSeparator", NSDecimalSeparator);
	checkKey(@"NSThousandsSeparator", NSThousandsSeparator);
	checkKey(@"NSDecimalDigits", NSDecimalDigits);
	checkKey(@"NSCurrencySymbol", NSCurrencySymbol);
	checkKey(@"NSEarlierTimeDesignations", NSEarlierTimeDesignations);
	checkKey(@"NSLaterTimeDesignations", NSLaterTimeDesignations);
	checkKey(@"NSThisDayDesignations", NSThisDayDesignations);
	checkKey(@"NSNextDayDesignations", NSNextDayDesignations);
	checkKey(@"NSNextNextDayDesignations", NSNextNextDayDesignations);
	checkKey(@"NSPriorDayDesignations", NSPriorDayDesignations);
	checkKey(@"NSDateTimeOrdering", NSDateTimeOrdering);
	checkKey(@"NSInternationalCurrencyString", NSInternationalCurrencyString);
	checkKey(@"NSNegativeCurrencyFormatString", NSNegativeCurrencyFormatString);
	checkKey(@"NSPositiveCurrencyFormatString", NSPositiveCurrencyFormatString);
	checkKey(@"NSYearMonthWeekDesignations", NSYearMonthWeekDesignations);
	checkKey(@"NSHourNameDesignations", NSHourNameDesignations);

	[pool release];
	printf("%s, %d failures\n", failures ? "FAIL" : "PASS", failures);
	return failures ? 1 : 0;
}
