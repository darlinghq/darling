/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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
/* The interaction and value classes: state that needs no window server. */
#import <UIKit/UIKit.h>
#include <stdio.h>

static int failures;

static void expect(BOOL ok, const char *what)
{
	if (!ok) {
		fprintf(stderr, "FAIL: %s\n", what);
		failures++;
	}
}

@interface Named : NSObject
@property (nonatomic, copy) NSString *name;
@end
@implementation Named
@end

int main(void)
{
	@autoreleasepool {
		UILocalizedIndexedCollation *collation = [UILocalizedIndexedCollation currentCollation];
		NSMutableArray *names = [NSMutableArray array];
		for (NSString *name in @[@"zoe", @"Émile", @"9lives"]) {
			Named *named = [[Named alloc] init];
			named.name = name;
			[names addObject:named];
		}
		expect(collation.sectionTitles.count == 27, "27 sections");
		expect([collation sectionForObject:names[1] collationStringSelector:@selector(name)] == 4, "accented E sorts under E");
		expect([collation sectionForObject:names[2] collationStringSelector:@selector(name)] == 26, "digits go under #");

		UICalendarSelectionMultiDate *dates = [[UICalendarSelectionMultiDate alloc] initWithDelegate:nil];
		expect(dates.selectedDates.count == 0, "no dates at first");
		UICalendarView *calendar = [[UICalendarView alloc] initWithFrame:CGRectMake(0, 0, 200, 200)];
		calendar.selectionBehavior = dates;
		expect(calendar.visibleDateComponents.month >= 1, "a visible month");

		UIPageControl *pages = [[UIPageControl alloc] initWithFrame:CGRectZero];
		UIPageControlTimerProgress *progress = [[UIPageControlTimerProgress alloc] initWithPreferredDuration:2];
		pages.numberOfPages = 3;
		pages.progress = progress;
		[progress setDuration:5 forPage:1];
		expect([progress durationForPage:0] == 2 && [progress durationForPage:1] == 5, "page durations");
		progress.currentProgress = 3;
		expect(progress.currentProgress == 1 && !progress.running, "progress is clamped, timer idle");

		UIPointerAccessory *arrow = [UIPointerAccessory arrowAccessoryWithPosition:UIPointerAccessoryPositionTop];
		UIPointerStyle *style = [UIPointerStyle systemPointerStyle];
		style.accessories = @[arrow];
		expect(style.accessories.count == 1 && arrow.position.offset == 14, "pointer accessory");

		expect(!UIScribbleInteraction.pencilInputExpected, "no Pencil");
		UIView *view = [[UIView alloc] initWithFrame:CGRectZero];
		UIBandSelectionInteraction *band = [[UIBandSelectionInteraction alloc] initWithSelectionHandler:^(UIBandSelectionInteraction *i) {}];
		[view addInteraction:band];
		expect(band.view == view && band.enabled, "interaction attaches");

		UIImageReader *reader = UIImageReader.defaultReader;
		expect([reader imageWithData:[NSData data]] == nil, "no image from no data");
	}
	if (!failures)
		puts("PASS UIKit interaction and value classes");
	return failures != 0;
}
