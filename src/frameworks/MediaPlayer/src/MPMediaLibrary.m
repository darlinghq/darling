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

#import <MediaPlayer/MediaPlayer.h>

// The media library, as observed with the public API on macOS 26.7.3 in an app without permission to use it. There the
// permission waits for the user; here there is no library to permit, so it is restricted from the start.
// Test: tests/src/mediaplayer_library.m

NSString *const MPErrorDomain = @"MPErrorDomain";
NSString *const MPMediaEntityPropertyPersistentID = @"persistentID";

@implementation MPMediaEntity

+ (BOOL) canFilterByProperty: (NSString *) property {
    return [property isEqual: MPMediaItemPropertyPersistentID];
}

- (id) valueForProperty: (NSString *) property {
    [NSException raise: NSInternalInconsistencyException
                format: @"Subclass %@ must implement -%@ defined in [%@ class].", [self class], NSStringFromSelector(_cmd), [self class]];
    return nil;
}

- (id) objectForKeyedSubscript: (id) key {
    return [self valueForProperty: key];
}

- (MPMediaEntityPersistentID) persistentID {
    return [[self valueForProperty: MPMediaItemPropertyPersistentID] unsignedLongLongValue];
}

- (void) enumerateValuesForProperties: (NSSet *) properties usingBlock: (void (^)(NSString *property, id value, BOOL *stop)) block {
    BOOL stop = NO;
    for (NSString *property in properties) {
        block(property, [self valueForProperty: property], &stop);
        if (stop)
            break;
    }
}

+ (BOOL) supportsSecureCoding {
    return YES;
}

- (instancetype) initWithCoder: (NSCoder *) coder {
    return [self init];
}

- (void) encodeWithCoder: (NSCoder *) coder {
}

@end

@implementation MPMediaItem

+ (BOOL) canFilterByProperty: (NSString *) property {
    static NSSet *filterable;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        filterable = [[NSSet alloc] initWithObjects: @"albumArtist", @"albumArtistPID", @"albumPID", @"albumTitle", @"artist",
            @"artistPID", @"assetURL", @"composer", @"composerPID", @"dateAdded", @"genre", @"genrePID", @"hasProtectedAsset",
            @"isCloudItem", @"isCompilation", @"isExplicit", @"isPreorder", @"mediaType", @"playCount", @"podcastPID",
            @"podcastTitle", @"rating", @"title", nil];
    });
    return [super canFilterByProperty: property] || [filterable containsObject: property];
}

// An item never changes.
- (id) copyWithZone: (NSZone *) zone {
    return [self retain];
}

+ (NSString *) persistentIDPropertyForGroupingType: (MPMediaGrouping) groupingType {
    switch (groupingType) {
        case MPMediaGroupingAlbum: return @"albumPID";
        case MPMediaGroupingArtist: return @"artistPID";
        case MPMediaGroupingAlbumArtist: return @"albumArtistPID";
        case MPMediaGroupingComposer: return @"composerPID";
        case MPMediaGroupingGenre: return @"genrePID";
        case MPMediaGroupingPlaylist: return @"playlistPersistentID";
        case MPMediaGroupingPodcastTitle: return @"podcastPID";
        default: return MPMediaItemPropertyPersistentID;
    }
}

+ (NSString *) titlePropertyForGroupingType: (MPMediaGrouping) groupingType {
    switch (groupingType) {
        case MPMediaGroupingAlbum: return MPMediaItemPropertyAlbumTitle;
        case MPMediaGroupingArtist: return MPMediaItemPropertyArtist;
        case MPMediaGroupingAlbumArtist: return MPMediaItemPropertyAlbumArtist;
        case MPMediaGroupingComposer: return MPMediaItemPropertyComposer;
        case MPMediaGroupingGenre: return MPMediaItemPropertyGenre;
        case MPMediaGroupingPodcastTitle: return @"podcastTitle";
        default: return MPMediaItemPropertyTitle;
    }
}

@end

@implementation MPMediaLibrary

@synthesize lastModifiedDate = _lastModifiedDate;

+ (MPMediaLibrary *) defaultMediaLibrary {
    static MPMediaLibrary *library;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        library = [[MPMediaLibrary alloc] init];
    });
    return library;
}

- (instancetype) init {
    self = [super init];
    if (self)
        _lastModifiedDate = [[NSDate alloc] init];
    return self;
}

- (void) dealloc {
    [_lastModifiedDate release];
    [super dealloc];
}

// The library never changes.
- (void) beginGeneratingLibraryChangeNotifications {
}

- (void) endGeneratingLibraryChangeNotifications {
}

+ (MPMediaLibraryAuthorizationStatus) authorizationStatus {
    return MPMediaLibraryAuthorizationStatusRestricted;
}

+ (void) requestAuthorization: (void (^)(MPMediaLibraryAuthorizationStatus status)) completionHandler {
    dispatch_async(dispatch_get_global_queue(0, 0), ^{
        completionHandler([self authorizationStatus]);
    });
}

static NSError *failure(MPErrorCode code) {
    return [NSError errorWithDomain: MPErrorDomain code: code userInfo: nil];
}

- (void) addItemWithProductID: (NSString *) productID completionHandler: (void (^)(NSArray<MPMediaEntity *> *entities, NSError *error)) completionHandler {
    if (completionHandler)
        dispatch_async(dispatch_get_main_queue(), ^{
            completionHandler(nil, failure(MPErrorPermissionDenied));
        });
}

// With metadata the playlist would be created.
- (void) getPlaylistWithUUID: (NSUUID *) uuid creationMetadata: (MPMediaPlaylistCreationMetadata *) creationMetadata completionHandler: (void (^)(MPMediaPlaylist *playlist, NSError *error)) completionHandler {
    MPErrorCode code = creationMetadata ? MPErrorPermissionDenied : MPErrorNotFound;
    dispatch_async(dispatch_get_main_queue(), ^{
        completionHandler(nil, failure(code));
    });
}

+ (BOOL) supportsSecureCoding {
    return YES;
}

- (instancetype) initWithCoder: (NSCoder *) coder {
    [self release];
    return (id)[[MPMediaLibrary defaultMediaLibrary] retain];
}

- (void) encodeWithCoder: (NSCoder *) coder {
}

@end
