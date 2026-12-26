/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 * Copyright (C) 2026 Georgii Dryndin (zitaker)
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

// CMGetProfileByAVID (ColorSync Manager Reference): it gets the current profile for a monitor and returns a CMError.
// Whatever the display has, a caller that gets noErr must be able to use the reference, and one that gets an error
// must not be left with an unset one: a program reads the reference only after noErr. That is all that is checked,
// so the test passes on a system whose displays have profiles and on one whose displays have none.

#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>

static int failures;

static void expect(const char* what, int ok)
{
	if (!ok) {
		printf("FAIL: %s\n", what);
		failures++;
	}
}

int main(void)
{
	CMProfileRef profile = (CMProfileRef) 0x1;
	OSErr err = CMGetProfileByAVID((CMDisplayIDType) CGMainDisplayID(), &profile);

	if (err == noErr) {
		expect("a profile is given when the call succeeds", profile != NULL && profile != (CMProfileRef) 0x1);
#ifndef __LP64__
		// The profile references of the legacy API are 32-bit only
		if (profile != NULL && profile != (CMProfileRef) 0x1)
			expect("the profile can be closed", CMCloseProfile(profile) == noErr);
#endif
	} else {
		expect("the reference is NULL when the call fails", profile == NULL);
	}

	profile = (CMProfileRef) 0x1;
	expect("a NULL reference pointer gives an error", CMGetProfileByAVID((CMDisplayIDType) CGMainDisplayID(), NULL) != noErr);

	if (failures == 0)
		puts("PASS");
	return failures ? 1 : 0;
}
