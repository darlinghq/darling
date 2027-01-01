/*
 This file is part of Darling.

 Copyright (C) 2027 Lubos Dolezel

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

// macOS has a keyboard setup application that programs look up by its bundle identifier. NSWorkspace finds it,
// and the URL gives a bundle with that identifier.

#import <AppKit/AppKit.h>
#include <stdio.h>

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	NSString *identifier = @"com.apple.KeyboardSetupAssistant";
	NSURL *url = [[NSWorkspace sharedWorkspace] URLForApplicationWithBundleIdentifier:identifier];
	NSBundle *bundle = url ? [NSBundle bundleWithURL:url] : nil;
	int failures = 0;

	if (!url) {
		fprintf(stderr, "FAIL: no application for the identifier\n");
		failures++;
	} else if (![[bundle bundleIdentifier] isEqualToString:identifier]) {
		fprintf(stderr, "FAIL: bundle at %s has identifier %s\n", [[url path] UTF8String],
			[[bundle bundleIdentifier] UTF8String]);
		failures++;
	}

	if (!failures)
		printf("PASS: %s\n", [[url path] UTF8String]);
	[pool drain];
	return failures ? 1 : 0;
}
