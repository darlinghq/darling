/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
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

#import <AppKit/AppKit.h>
#import "AUAppDelegate.h"

int main(int argc, const char *argv[])
{
    @autoreleasepool {
        NSApplication *application = [NSApplication sharedApplication];
        AUAppDelegate *delegate = [[AUAppDelegate alloc] init];
        application.delegate = delegate;
        // "--compress <path>…" (the Finder's Compress) archives the items; documents opened are expanded
        NSArray<NSString *> *arguments = [[NSProcessInfo processInfo] arguments];
        NSUInteger compress = [arguments indexOfObject:@"--compress"];
        if (compress != NSNotFound) {
            NSMutableArray<NSURL *> *items = [NSMutableArray array];
            for (NSUInteger i = compress + 1; i < [arguments count]; i++)
                [items addObject:[NSURL fileURLWithPath:arguments[i]]];
            if ([items count] > 0)
                [delegate compressItemsAtLaunch:items];
        }
        [application run];
    }
    return 0;
}
