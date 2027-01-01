/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

#import <iTunesLibrary/ITLibrary.h>

// Darling has no music library, so no library can be opened. The pages say that
// a failed initializer returns nil and gives an NSError, and name no error
// domain or code. GUESS: macOS fails like this where it has no library.
// The other methods need a library and are not reached; they stay because they
// are public, and i386 does not synthesize the properties' getters.
@implementation ITLibrary

+ (instancetype)libraryWithAPIVersion:(NSString *)requestedAPIVersion error:(NSError **)error
{
    return [[[self alloc] initWithAPIVersion:requestedAPIVersion error:error] autorelease];
}

+ (instancetype)libraryWithAPIVersion:(NSString *)requestedAPIVersion options:(ITLibInitOptions)options error:(NSError **)error
{
    return [[[self alloc] initWithAPIVersion:requestedAPIVersion options:options error:error] autorelease];
}

- (instancetype)init
{
    // GUESS: no page says what plain init does; it asks for version 1.0, which
    // the pages give for a caller that does not know one.
    return [self initWithAPIVersion:@"1.0" error:NULL];
}

- (instancetype)initWithAPIVersion:(NSString *)requestedAPIVersion error:(NSError **)error
{
    return [self initWithAPIVersion:requestedAPIVersion options:ITLibInitOptionNone error:error];
}

- (instancetype)initWithAPIVersion:(NSString *)requestedAPIVersion options:(ITLibInitOptions)options error:(NSError **)error
{
    // GUESS: the error is Foundation's "no such file" one.
    if (error != NULL) {
        *error = [NSError errorWithDomain:NSCocoaErrorDomain code:NSFileReadNoSuchFileError userInfo:nil];
    }
    [self release];
    return nil;
}

- (NSArray<ITLibMediaItem *> *)allMediaItems
{
    return [NSArray array];
}

- (NSArray<ITLibPlaylist *> *)allPlaylists
{
    return [NSArray array];
}

- (NSURL *)mediaFolderLocation
{
    return nil;
}

- (BOOL)reloadData
{
    return NO;
}

- (void)unloadData
{
}

- (ITLibArtwork *)artworkForMediaFile:(NSURL *)mediaFileURL
{
    return nil;
}

@end
