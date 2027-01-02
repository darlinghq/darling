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

// Archive Utility: expands the archives it is asked to open (double-clicking one in a file manager, or "open" on it)
// one after the other, and quits when it is done if it was started for them. Started without any, it stays running
// with File > Open, which asks for archives to expand.
@interface AUAppDelegate : NSObject <NSApplicationDelegate>

// Compresses these items once the application has launched, then quits
- (void)compressItemsAtLaunch:(NSArray<NSURL *> *)items;

@end
