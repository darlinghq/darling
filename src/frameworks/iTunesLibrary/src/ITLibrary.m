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

// GUESS: what macOS does without a music library is not documented. Every
// initializer succeeds with an empty library, does not check the requested
// version and leaves *error alone.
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
    // The header makes -init unavailable, but it can still be sent at run time.
    // GUESS: it then gives a library for "1.0", the version the pages give for
    // a caller that does not know one.
    return [self initWithAPIVersion:@"1.0" error:NULL];
}

- (instancetype)initWithAPIVersion:(NSString *)requestedAPIVersion error:(NSError **)error
{
    return [self initWithAPIVersion:requestedAPIVersion options:ITLibInitOptionNone error:error];
}

- (instancetype)initWithAPIVersion:(NSString *)requestedAPIVersion options:(ITLibInitOptions)options error:(NSError **)error
{
    return [super init];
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
    // GUESS: reloading the empty library succeeds.
    return YES;
}

- (void)unloadData
{
}

- (ITLibArtwork *)artworkForMediaFile:(NSURL *)mediaFileURL
{
    // GUESS: no artwork is extracted, which the documented nil result covers.
    return nil;
}

@end
