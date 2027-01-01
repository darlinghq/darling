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

#import <Foundation/Foundation.h>

extern NSErrorDomain const AUCompressorErrorDomain;

// Compresses items into one PKZip archive next to them, as the Finder's Compress does on macOS: one item gives
// "<name>.zip", several give "Archive.zip" holding them at its top level. A name that is taken gets " 2", " 3", …
// before its extension. The archive is what "ditto -c -k --sequesterRsrc" writes (with --keepParent for a folder), so
// resource forks and Finder info are in its __MACOSX entries.
@interface AUCompressor : NSObject

// Items in different folders are archived next to the first one.
- (instancetype)initWithItems:(NSArray<NSURL *> *)items;

@property (readonly) NSArray<NSURL *> *items;
// The name the archive has if nothing has it
@property (readonly) NSString *archiveName;

// Stops a compression running on another thread.
- (void)stop;

// The archive, or nil and the error (NSUserCancelledError when stopped). Nothing is left behind on failure. Takes as
// long as the items do: not for the main thread.
- (NSURL *)compress:(NSError **)error;

@end
