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

@class AUExpander;

// Called on the thread that expands, not the main thread.
@protocol AUExpanderDelegate <NSObject>
@optional
// Progress of the whole archive, 0 to 1; negative while its size is not known
- (void)expander:(AUExpander *)expander didProgress:(double)fraction;
// The password an archive asks for; nil gives up (the expansion then fails with a password error)
- (NSString *)expanderNeedsPassword:(AUExpander *)expander;
// YES stops the expansion
- (BOOL)expanderShouldStop:(AUExpander *)expander;
@end

extern NSErrorDomain const AUExpanderErrorDomain;

typedef NS_ENUM(NSInteger, AUExpanderError) {
    AUExpanderErrorUnrecognized = 1, // not an archive any format of the library knows
    AUExpanderErrorFailed = 2,       // reading or writing failed; the description says how
    AUExpanderErrorPassword = 3,     // the archive needs a password it didn't get
    AUExpanderErrorEmpty = 4,        // nothing in it to expand
};

// Expands one archive next to itself, as Archive Utility does on macOS: an archive with one top-level item gives that
// item in the archive's folder; one with several gives a folder named after the archive holding them. A name that is
// taken gets " 2", " 3", … before its extension. What the formats store (resource forks, Finder info, permissions) is
// kept as the file system's extended attributes by XADMaster.
@interface AUExpander : NSObject

- (instancetype)initWithArchiveURL:(NSURL *)archive;

@property (readonly) NSURL *archiveURL;
@property (weak) id<AUExpanderDelegate> delegate;

// Expands into the archive's folder. The created item, or nil and the error (NSUserCancelledError when stopped).
// Nothing is left behind on failure. Takes as long as the archive does: not for the main thread.
- (NSURL *)expand:(NSError **)error;

// The URL for an item called name in folder: with that name if nothing has it, otherwise "base 2.ext", "base 3.ext", …
+ (NSURL *)URLForName:(NSString *)name inFolder:(NSURL *)folder;

@end
