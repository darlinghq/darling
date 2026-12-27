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
/* Section snapshots, cell configuration states, accessories and background
 * configurations: the parts of the list API that need no window. */
#import <UIKit/UIKit.h>
#include <stdio.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

int main(void)
{
	@autoreleasepool {
		NSDiffableDataSourceSectionSnapshot *snapshot = [[NSDiffableDataSourceSectionSnapshot alloc] init];
		[snapshot appendItems:@[ @"a", @"b" ]];
		[snapshot appendItems:@[ @"a1", @"a2" ] intoParentItem:@"a"];
		CHECK([snapshot containsItem:@"a1"]);
		CHECK([snapshot levelOfItem:@"a"] == 0 && [snapshot levelOfItem:@"a1"] == 1);
		CHECK([[snapshot parentOfChildItem:@"a2"] isEqual:@"a"]);
		/* Collapsed children are not visible. */
		CHECK(![snapshot isExpanded:@"a"]);
		CHECK([[snapshot visibleItems] isEqualToArray:(@[ @"a", @"b" ])]);
		[snapshot expandItems:@[ @"a" ]];
		CHECK([[snapshot visibleItems] isEqualToArray:(@[ @"a", @"a1", @"a2", @"b" ])]);
		CHECK([snapshot isVisible:@"a2"]);
		[snapshot deleteItems:@[ @"a" ]];
		CHECK(![snapshot containsItem:@"a1"] && [[snapshot items] isEqualToArray:@[ @"b" ]]);

		NSDiffableDataSourceSectionSnapshot *copy = [snapshot copy];
		[copy appendItems:@[ @"c" ]];
		CHECK([[snapshot items] count] == 1 && [[copy items] count] == 2);

		NSDiffableDataSourceSnapshot *data = [[NSDiffableDataSourceSnapshot alloc] init];
		[data appendSectionsWithIdentifiers:@[ @"s" ]];
		[data appendItemsWithIdentifiers:@[ @1, @2 ]];
		[data reconfigureItemsWithIdentifiers:@[ @2 ]];
		CHECK([[data reconfiguredItemIdentifiers] isEqualToArray:@[ @2 ]]);

		UIListContentConfiguration *content = [UIListContentConfiguration subtitleCellConfiguration];
		content.text = @"title";
		UIListContentConfiguration *second = [content copy];
		second.text = @"other";
		CHECK([content.text isEqualToString:@"title"]);

		UIBackgroundConfiguration *background = [UIBackgroundConfiguration listCellConfiguration];
		background.cornerRadius = 4;
		CHECK([[background copy] cornerRadius] == 4);

		UICellAccessoryDisclosureIndicator *indicator = [[UICellAccessoryDisclosureIndicator alloc] init];
		CHECK([indicator isKindOfClass:[UICellAccessory class]]);
		CHECK([[[UICellAccessoryLabel alloc] initWithText:@"3"] text] != nil);

		UITableViewCell *cell = [[UITableViewCell alloc] initWithStyle:UITableViewCellStyleDefault reuseIdentifier:@"r"];
		CHECK([[cell configurationState] isSelected] == NO);
		cell.selected = YES;
		CHECK([[cell configurationState] isSelected]);
		__block int updates = 0;
		cell.configurationUpdateHandler = ^(__kindof UITableViewCell *updated, UICellConfigurationState *state) {
			updates++;
		};
		[cell setNeedsUpdateConfiguration];
		[cell layoutIfNeeded];
		CHECK(updates >= 1);

		printf("PASS\n");
	}
	return 0;
}
