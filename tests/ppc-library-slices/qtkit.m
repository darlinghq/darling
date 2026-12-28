// Copyright (C) 2026 Lubos Dolezel

#import <Foundation/Foundation.h>
#import <QTKit/QTMovie.h>
#import <QTKit/QTTime.h>
#import <QTKit/QTTimeRange.h>
#include <stdio.h>

int main(void)
{
	NSAutoreleasePool* pool = [[NSAutoreleasePool alloc] init];
	NSError* error = nil;
	QTMovie* movie = [QTMovie movieWithFile:@"/a/path/that/does/not/exist.mov" error:&error];
	if (movie || !error)
		return 1;
#if defined(__ppc__)
	// No movie can be opened on PowerPC, so no file type is listed.
	if ([QTMovie canInitWithFile:@"/a.mov"] || [[QTMovie movieFileTypes:0] count] != 0)
		return 1;
#endif

	QTTime sum = QTTimeIncrement(QTMakeTime(1, 2), QTMakeTime(1, 3));
	if (sum.timeValue != 5 || sum.timeScale != 6 || sum.flags != 0)
		return 1;
	QTTimeRange range = QTMakeTimeRange(QTMakeTime(2, 5), QTMakeTime(3, 5));
	if (range.time.timeValue != 2 || range.time.timeScale != 5 ||
		range.duration.timeValue != 3 || range.duration.timeScale != 5)
		return 1;
	if (![QTStringFromTime(sum) isEqualToString:@"0:00:00:00.05/6"])
		return 1;

	[pool drain];
	puts("PASS");
	return 0;
}
