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
/* Bar items adopt UIAppearance, as documented: customisations sent to
 * UIBarButtonItem's proxies reach the items a bar shows, the contained-in
 * ones only inside bars of that class. */
#import <UIKit/UIKit.h>
#include <stdio.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

int main(void)
{
	@autoreleasepool {
		CHECK([UIBarButtonItem conformsToProtocol:@protocol(UIAppearance)]);
		id proxy = [UIBarButtonItem appearance];
		CHECK(proxy != nil && proxy == [UIBarButtonItem appearance]);
		[proxy setTintColor:[UIColor redColor]];
		[[UIBarButtonItem appearanceWhenContainedInInstancesOfClasses:@[[UIToolbar class]]] setTintColor:[UIColor blueColor]];

		UIBarButtonItem *inToolbar = [[UIBarButtonItem alloc] initWithTitle:@"A" style:UIBarButtonItemStylePlain target:nil action:NULL];
		UIToolbar *toolbar = [[UIToolbar alloc] initWithFrame:CGRectMake(0, 0, 320, 44)];
		[toolbar setItems:@[inToolbar]];
		/* The contained-in customisation is the more specific one. */
		CHECK([[inToolbar tintColor] isEqual:[UIColor blueColor]]);

		UIBarButtonItem *inNavigationBar = [[UIBarButtonItem alloc] initWithTitle:@"B" style:UIBarButtonItemStylePlain target:nil action:NULL];
		UINavigationItem *navigationItem = [[UINavigationItem alloc] initWithTitle:@"T"];
		[navigationItem setRightBarButtonItem:inNavigationBar];
		UINavigationBar *bar = [[UINavigationBar alloc] initWithFrame:CGRectMake(0, 0, 320, 44)];
		[bar setItems:@[navigationItem]];
		[bar layoutIfNeeded];
		CHECK([[inNavigationBar tintColor] isEqual:[UIColor redColor]]);

		/* An item no bar has shown is left alone. */
		UIBarButtonItem *loose = [[UIBarButtonItem alloc] initWithTitle:@"C" style:UIBarButtonItemStylePlain target:nil action:NULL];
		CHECK([loose tintColor] == nil);
	}
	printf("OK: bar item appearance\n");
	return 0;
}
