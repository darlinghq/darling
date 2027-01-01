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

// The small window Archive Utility shows while it expands an archive: what it expands, a progress bar and Stop.
@interface AUProgressWindowController : NSWindowController

// message says what is being done, such as "Expanding “a.zip”…"
- (instancetype)initWithMessage:(NSString *)message;

// The progress bar: 0 to 1, or negative for one that only shows activity
- (void)setFraction:(double)fraction;

// Called, on the main thread, when Stop is clicked or the window is closed
@property (copy) void (^stopHandler)(void);

@end
