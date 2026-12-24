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

// Host Browser is the application of the prefix that opens web addresses (it declares the http and https schemes).
// Web pages are shown by the host's browser: every URL the application is asked to open goes to LaunchServices
// without an application, which hands web addresses to the host's desktop. A program that asks which application
// opens web pages, and then opens one with it, gets the host's browser that way.

#import <AppKit/AppKit.h>

// How long the application stays after the last URL, for a program that opens several in a row.
static const NSTimeInterval kIdleSeconds = 5.0;

@interface HBAppDelegate : NSObject <NSApplicationDelegate>
@end

@implementation HBAppDelegate

- (void)quitWhenIdle
{
    [NSObject cancelPreviousPerformRequestsWithTarget:NSApp selector:@selector(terminate:) object:nil];
    [NSApp performSelector:@selector(terminate:) withObject:nil afterDelay:kIdleSeconds];
}

- (void)application:(NSApplication *)application openURLs:(NSArray<NSURL *> *)urls
{
    for (NSURL *url in urls) {
        if (![[NSWorkspace sharedWorkspace] openURL:url])
            NSLog(@"Host Browser: the host did not open %@", url);
    }
    [self quitWhenIdle];
}

- (void)applicationDidFinishLaunching:(NSNotification *)notification
{
    // Opened without a URL there is nothing to show.
    [self quitWhenIdle];
}

@end

int main(int argc, const char *argv[])
{
    @autoreleasepool {
        NSApplication *application = [NSApplication sharedApplication];
        HBAppDelegate *delegate = [[HBAppDelegate alloc] init];
        application.delegate = delegate;
        [application run];
    }
    return 0;
}
