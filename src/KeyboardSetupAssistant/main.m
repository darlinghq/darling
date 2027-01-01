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

// The keyboard of a Darling process is the host's: there is nothing to identify or to set up here. Opened by
// the user, the application says that and quits.

#import <AppKit/AppKit.h>

@interface KSAAppDelegate : NSObject <NSApplicationDelegate>
@end

@implementation KSAAppDelegate

- (void)applicationDidFinishLaunching:(NSNotification *)notification
{
	NSAlert *alert = [[NSAlert alloc] init];
	[alert setMessageText:@"The keyboard is set up by the host system"];
	[alert setInformativeText:@"Darling uses the keyboard type and layout of the host system. "
		@"Change them in the settings of your host desktop."];
	[NSApp activateIgnoringOtherApps:YES];
	[alert runModal];
	[alert release];
	[NSApp terminate:nil];
}

@end

int main(int argc, const char *argv[])
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	NSApplication *application = [NSApplication sharedApplication];
	KSAAppDelegate *delegate = [[KSAAppDelegate alloc] init];
	[application setDelegate:delegate];
	[application run];
	[delegate release];
	[pool drain];
	return 0;
}
